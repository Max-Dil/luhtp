# luhtp.psql

PostgreSQL driver for luhtp. Non-blocking, built on libpq and libuv. Supports connection pooling and prepared statements.

Queries must run inside a coroutine (for example, inside `luhtp.spawn`). The driver yields the coroutine while waiting for the database, so the event loop keeps running.

```lua
local psql = require("luhtp.psql")
```

## Quick start

```lua
local luhtp = require("luhtp")
local psql = require("luhtp.psql")

local pool = assert(psql.pool({
  host = "127.0.0.1",
  port = 5432,
  dbname = "game",
  user = "game",
  password = "secret",
  max_conns = 16,
}))

assert(pool:prepare("player_by_id", "SELECT id, name, gold FROM players WHERE id = $1"))

luhtp.spawn(function()
  local rows, err = pool:execute("player_by_id", 42)
  if not rows then
    print("error:", err)
    return
  end
  print(rows[1] and rows[1].name)
end)
```

## Functions

### psql.pool(options)

Creates a connection pool. Connections are opened lazily, when the first request needs them.

**Parameters**

- `options` (table): connection settings and pool settings.

**Returns**

- `pool` on success.
- `nil, error` on failure.

**Options**

All keys except `max_conns` are passed to libpq as connection parameters. Common keys:

| Key | Description |
|---|---|
| `host` | Server host name or address. |
| `port` | Server port. Default: `5432`. |
| `dbname` | Database name. |
| `user` | User name. |
| `password` | Password. |
| `sslmode` | SSL mode, for example `disable`, `require`. |
| `connect_timeout` | Connection timeout in seconds. |

Other libpq keys are also accepted.

| Key | Description |
|---|---|
| `max_conns` | Maximum number of open connections. Default: `10`. Minimum: `1`. |

Option values must be strings or numbers. Option names must be strings.

```lua
local pool, err = psql.pool({
  host = "db.local",
  dbname = "game",
  user = "game",
  password = "secret",
  max_conns = 8,
})
if not pool then
  print(err)
end
```

### pool:query(sql, ...)

Runs a SQL statement without a prepared name. Parameters use `$1`, `$2`, and so on.

**Parameters**

- `sql` (string): SQL text.
- `...`: parameter values. Supported types: `nil`, boolean, number, string.

**Returns**

- For `SELECT` (and other statements that return rows): `rows` (array of tables), `row_count`.
- For other statements: `{}`, `affected_rows`.
- On error: `nil, error_message, sqlstate`.

```lua
local rows, err = pool:query("SELECT id, name FROM players WHERE gold > $1", 1000)
if rows then
  for i, row in ipairs(rows) do
    print(row.id, row.name)
  end
end
```

### pool:prepare(name, sql)

Registers a named prepared statement in the pool. The statement is not sent to the database yet. Each connection prepares it on first use with `pool:execute`.

Calling `prepare` again with the same name and the same SQL does nothing and returns `true`. Calling it with the same name and different SQL returns an error.

**Parameters**

- `name` (string): statement name.
- `sql` (string): SQL text.

**Returns**

- `true` on success.
- `nil, error_message` on failure.

```lua
local ok, err = pool:prepare("add_gold", "UPDATE players SET gold = gold + $1 WHERE id = $2")
if not ok then
  print(err)
end
```

### pool:execute(name, ...)

Runs a statement registered with `pool:prepare`.

**Parameters**

- `name` (string): name passed to `prepare`.
- `...`: parameter values.

**Returns**

Same as `pool:query`.

If the name is not registered, returns `nil, "unknown prepared statement"`.

```lua
local rows, affected = pool:execute("add_gold", 100, 42)
```

### pool:acquire()

Takes one connection from the pool and keeps it for exclusive use. Use it for transactions or for several statements that must run on the same connection.

The connection must be returned with `conn:release()`. If it is not released, the garbage collector releases it later, but do this explicitly.

**Returns**

- `conn` on success.
- `nil, error_message` on failure.

```lua
local conn, err = pool:acquire()
if not conn then
  print(err)
  return
end
```

### pool:close()

Closes the pool. Idle connections are closed immediately. Connections in use are closed when released. Pending requests fail with `"pool closed"`.

After `close`, any call on the pool raises an error.

You must call `pool:close()` in a worker thread before the thread ends. Open connections block the loop from closing.

```lua
pool:close()
```

### conn:query(sql, ...)

Same as `pool:query`, but runs on the acquired connection.

```lua
local conn = assert(pool:acquire())
conn:query("BEGIN")
conn:query("UPDATE players SET gold = gold - $1 WHERE id = $2", 100, 42)
conn:query("UPDATE players SET gold = gold + $1 WHERE id = $2", 100, 43)
conn:query("COMMIT")
conn:release()
```

### conn:execute(name, ...)

Same as `pool:execute`, but runs on the acquired connection.

### conn:release()

Returns the connection to the pool. After this call the connection object can no longer be used. Using it raises an error.

Raises an error if a request is still running on this connection.

```lua
conn:release()
```

## Results

### Row results

`SELECT` returns an array of tables. Each table maps column names to values.

```lua
local rows = pool:query("SELECT id, name FROM players")
-- rows = { {id = 1, name = "Max"}, {id = 2, name = "Anna"} }
```

Empty result: `rows` is `{}`.

### Affected rows

Statements without rows (`INSERT`, `UPDATE`, `DELETE`, and so on) return `{}` and the number of affected rows.

```lua
local _, affected = pool:query("DELETE FROM sessions WHERE expires < now()")
print(affected)
```

### Errors

On error the function returns `nil`, the error message, and the SQLSTATE code when the server provides one.

```lua
local rows, err, state = pool:query("SELECT * FROM missing_table")
if not rows then
  print(err)   -- relation "missing_table" does not exist
  print(state) -- 42P01
end
```

## Value conversion

### Parameters sent to PostgreSQL

| Lua type | Sent as |
|---|---|
| `nil` | `NULL` |
| `boolean` | `true` or `false` |
| `number` (integer value) | integer text |
| `number` (fractional value) | floating-point text |
| `string` | string text |

Other types (tables, functions, userdata) are not supported and return an error. Strings with embedded `\0` are not supported.

### Values returned from PostgreSQL

| PostgreSQL type | Lua type |
|---|---|
| `NULL` | `nil` |
| `boolean` | boolean |
| `smallint`, `integer` | number |
| `bigint` | number if within ±2^53, otherwise string |
| `real`, `double precision` | number |
| all other types | string |

Numeric, date, time, JSON, arrays, and other types are returned as strings in the text format used by PostgreSQL.

## Threads

The pool belongs to the thread where it was created. Using a pool or a connection from another thread raises an error.

To use the database from a worker thread, create a pool inside that worker. Use `luhtp.thread` to start the worker.

```lua
local thread = require("luhtp.thread")

local t, err = thread.create(function()
  local luhtp = require("luhtp")
  local psql = require("luhtp.psql")

  local pool = assert(psql.pool({
    dbname = "game",
    user = "game",
    password = "secret",
    max_conns = 4,
  }))

  luhtp.spawn(function()
    local rows, qerr = pool:query("SELECT count(*) AS n FROM players")
    if rows then
      print("players:", rows[1].n)
    else
      print("error:", qerr)
    end
    pool:close()
  end)
end)

if not t then
  print(err)
  return
end

local werr = t:wait()
if werr then
  print("worker error:", werr)
end
```

A worker with its own pool can also run queries on a schedule. Each worker keeps its own connections.

```lua
local thread = require("luhtp.thread")

local t = assert(thread.create(function()
  local luhtp = require("luhtp")
  local psql = require("luhtp.psql")

  local pool = assert(psql.pool({ dbname = "game", user = "game", max_conns = 2 }))
  assert(pool:prepare("online_count", "SELECT count(*) AS n FROM sessions WHERE active"))

  luhtp.spawn(function()
    for _ = 1, 3 do
      local rows = pool:execute("online_count")
      if rows then
        print("online:", rows[1].n)
      end
      luhtp.sleep(1000)
    end
    pool:close()
  end)
end))

t:wait()
```

## Limitations

- Each request must run inside a coroutine.
- Do not call pool or connection methods inside `pcall`. The coroutine cannot yield inside `pcall` in LuaJIT.
- No automatic retry. If a connection fails, the current request returns an error. The next request opens a new connection.
- No transaction helper. Use `BEGIN`, `COMMIT`, and `ROLLBACK` through `conn:query`.
- No `COPY`, `LISTEN/NOTIFY`, or streaming results. All rows are loaded into memory.
- Prepared statements are per connection. The first `execute` on each connection prepares the statement.