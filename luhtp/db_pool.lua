--[[
Usage example:
local conn_pool = luhtp.db_pool:new(function ()
    local conn = sqlite.open({ path = "test.db" })
    sqlite.exec(conn, "PRAGMA journal_mode = WAL;")
    sqlite.exec(conn, "CREATE TABLE IF NOT EXISTS users (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT, age INTEGER)")
    return conn
end, 16)

lunet.spawn(function ()
    local c1 = conn_pool:get()
    tx.transaction(c1, function(t)
        t.exec("INSERT INTO users (name, age) VALUES (?, ?)", "Alice", 30)
        return true
    end, "IMMEDIATE")
    conn_pool:free(c1)

    local c2 = conn_pool:get()
    local rows = sqlite.query(c2, "SELECT * FROM users")
    for _, r in ipairs(rows) do print(r.id, r.name, r.age) end

    tx.transaction(c2, function(t)
        local row = t.query_row("SELECT age FROM users WHERE name = ?", "Alice")
        if row then t.exec("UPDATE users SET age = ? WHERE name = ?", row.age + 1, "Alice") end
        return true
    end, "IMMEDIATE")
    conn_pool:free(c2)

    for i = 1, conn_pool.count do sqlite.close(conn_pool.items[i]) end
    conn_pool.count = 0
end)
]]

local db_pool = {}
db_pool.__index = db_pool

function db_pool:new(create, max, meta)
    local obj = {
        max    = max,
        count  = 0,
        items  = max and table.new(max, 0) or {},
        meta   = meta,
        create = create
    }

    return setmetatable(obj, db_pool)
end

function db_pool:get()
    local count = self.count
    if count > 0 then
        local item = self.items[count]
        self.items[count] = nil
        self.count = count - 1
        return item
    end

    if self.create then
        local obj = self:create()
        if self.meta then
            return setmetatable(obj, self.meta)
        end
        return obj
    end
end

function db_pool:free(item)
    if self.max and self.count >= self.max then
        return
    end
    local count = self.count
    count = count + 1
    self.items[count] = item
    self.count = count
end

return db_pool