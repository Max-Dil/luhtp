--[[
MIT License

Copyright (c) 2025 xialeistudio
Copyright (c) 2025 - 2026 Simon Massey

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
]]

--[[
  lunet.sqlite3_tx — transaction wrapper for lunet.sqlite3

  Deliberately standalone. The postgres and mysql drivers ship their own
  equivalent modules (lunet.postgres_tx, lunet.mysql_tx). An application
  builds one driver, not three, and the three databases differ in ways a
  shared abstraction would have to paper over. These files are free to
  diverge.

  Why this exists
  ---------------
  A transaction lives on a *connection*, not on a coroutine. The trap this
  module closes is the natural-looking connection pool that checks a
  connection out per call and returns it afterwards:

      db.query(cfg, "BEGIN")     -- connection A
      db.query(cfg, "UPDATE ...")-- connection B  <-- not in the transaction
      db.query(cfg, "COMMIT")    -- connection C  <-- commits nothing

  transaction() takes the connection itself and holds it for the whole
  transaction, so there is no window in which a pool could hand it to
  someone else.

  Usage
  -----
      local sqlite = require("lunet.sqlite3")
      local tx = require("lunet.sqlite3_tx")

      local conn = sqlite.open("app.db")

      local ok, err = tx.transaction(conn, function(t)
          t.exec("DELETE FROM nodes WHERE path = ?", dst)
          local r = t.exec("UPDATE nodes SET path = ? WHERE path = ? AND version = ?",
                           dst, src, version)
          if r.affected_rows == 0 then
              return nil, "version conflict"   -- rolls back the DELETE too
          end
          return true
      end, "IMMEDIATE")

      if not ok then
          if err.poisoned then sqlite.close(conn) end
      end

  Contract
  --------
  * fn receives a tx handle. Only calls made through that handle are part of
    the transaction:
      - t.query(sql, ...)      -> rows (array of row tables); raises on error
      - t.query_row(sql, ...)  -> first row or nil; raises on error
      - t.exec(sql, ...)       -> { affected_rows, last_insert_id }; raises on error
    Use t.exec for INSERT/UPDATE/DELETE: affected_rows is what a
    compare-and-set needs, and t.query does not report it.

  * COMMIT happens only if fn returns a non-nil first value. Returning nil
    (optionally with a reason) rolls back.

  * An error raised inside fn rolls back and is surfaced; it never partially
    commits.

  * Returns fn's first two results on COMMIT, or nil + err after a rollback.

  * err is a table: err.message (also what tostring(err) and concatenation
    give) and err.poisoned. poisoned is true when the BEGIN, COMMIT or
    ROLLBACK itself failed — close the connection rather than reusing it.

  SQLite notes
  ------------
  * Placeholders are ? (not $1).

  * The third argument selects the locking mode, since SQLite's default is
    the one that surprises people:

      "DEFERRED"  (default) no lock until the first read/write. Another
                  writer can take the write lock first, so your first
                  UPDATE inside the transaction can fail with SQLITE_BUSY
                  even though BEGIN succeeded.
      "IMMEDIATE" takes the write lock at BEGIN. Prefer this for any
                  read-then-write sequence, including compare-and-set.
      "EXCLUSIVE" also blocks readers.

    Pass "IMMEDIATE" when the transaction will write. It converts a
    mid-transaction busy failure into an up-front one.

  * Unlike Postgres, a statement error does not poison the session: SQLite
    lets you catch a t.* error inside fn and keep going. Doing so is still
    usually wrong, but it will not fail every subsequent statement.

  * SQLite has no server. "Pinning" here is about not letting a pool hand
    the same handle to another coroutine mid-transaction — a single file
    handle with an open transaction is not shareable.
]]

local native = require("sqlite3")

local M = {}

local TX_ERR = {}

local BEGIN_MODES = {
    DEFERRED = "BEGIN DEFERRED",
    IMMEDIATE = "BEGIN IMMEDIATE",
    EXCLUSIVE = "BEGIN EXCLUSIVE"
}

local function text(v)
    if type(v) == "table" and v.message ~= nil then
        return v.message
    end
    return tostring(v)
end

local err_mt = {
    __tostring = function(e) return e.message end,
    __concat = function(a, b) return text(a) .. text(b) end,
}

local function mkerr(message, poisoned)
    return setmetatable({
        message = message or "unknown error",
        poisoned = poisoned and true or false,
    }, err_mt)
end

local tx_pool = {}
local pool_sz = 0

local function create_tx_bundle()
    local tx_conn
    local tx = {}

    function tx.query(sql, ...)
        local rows, e = native.query(tx_conn, sql, ...)
        if not rows then
            error({ [TX_ERR] = e or "query failed" }, 0)
        end
        return rows
    end

    function tx.query_row(sql, ...)
        local rows, e = native.query(tx_conn, sql, ...)
        if not rows then
            error({ [TX_ERR] = e or "query failed" }, 0)
        end
        return rows[1]
    end

    function tx.exec(sql, ...)
        local res, e = native.exec(tx_conn, sql, ...)
        if not res then
            error({ [TX_ERR] = e or "exec failed" }, 0)
        end
        return res
    end

    local function set_conn(c)
        tx_conn = c
    end

    return { tx, set_conn }
end

---Run fn inside a transaction on one pinned connection.
---@param conn userdata Connection from lunet.sqlite3 open()
---@param fn function Receives a tx handle; return non-nil to COMMIT
---@param mode string|nil "DEFERRED" (default), "IMMEDIATE" or "EXCLUSIVE"
---@return any|nil result fn's first result on COMMIT, nil after ROLLBACK
---@return any err fn's second result on COMMIT, or the error table 
function M.transaction(conn, fn, mode)
    if conn == nil then
        return nil, mkerr("transaction requires a connection", false)
    end

    local begin_sql = BEGIN_MODES[mode or "DEFERRED"]
    if not begin_sql then
        return nil, mkerr("invalid transaction mode: " .. tostring(mode), false)
    end

    local began, berr = native.exec(conn, begin_sql)
    if not began then
        return nil, mkerr(berr or "BEGIN failed", true)
    end

    local bundle
    if pool_sz > 0 then
        bundle = tx_pool[pool_sz]
        tx_pool[pool_sz] = nil
        pool_sz = pool_sz - 1
    else
        bundle = create_tx_bundle()
    end

    local tx = bundle[1]
    local set_conn = bundle[2]

    set_conn(conn)

    local ok, r1, r2 = pcall(fn, tx)

    set_conn(nil)

    pool_sz = pool_sz + 1
    tx_pool[pool_sz] = bundle

    if ok and r1 ~= nil then
        local committed, cerr = native.exec(conn, "COMMIT")
        if not committed then
            return nil, mkerr(cerr or "COMMIT failed", true)
        end
        return r1, r2
    end

    local rolled, rerr = native.exec(conn, "ROLLBACK")
    local poisoned = not rolled

    local message
    if not ok then
        if type(r1) == "table" and r1[TX_ERR] ~= nil then
            message = r1[TX_ERR]
        else
            message = text(r1)
        end
    else
        message = r2 ~= nil and text(r2) or "transaction aborted"
    end

    if poisoned then
        message = message .. " (ROLLBACK also failed: " .. tostring(rerr) .. ")"
    end

    return nil, mkerr(message, poisoned)
end

return M