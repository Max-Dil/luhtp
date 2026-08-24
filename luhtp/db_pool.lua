--[[
local conn_pool = luhtp.db_pool:new(
function (conn) -- init
    sqlite.exec(conn, "CREATE TABLE IF NOT EXISTS users (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT, age INTEGER)")
end,
function () -- create
    local conn, err = sqlite.open({ path = "test.db" })
    sqlite.exec(conn, "PRAGMA journal_mode = WAL;")
    print("New connection", conn, err)
    return conn
end,
function (conn) -- close
    sqlite.close(conn)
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

    conn_pool:close()
end)
]]

local lunet = require("lunet")

local db_pool = {}
db_pool.__index = db_pool

function db_pool:new(init, create, close, max, meta)
    local obj = {
        max              = max,
        count            = 0,
        total_count      = 0,
        items            = max and table.new(max, 0) or {},
        meta             = meta,
        create           = create,
        close            = close,
        initialized      = false,

        waiters          = {},
        waiters_count    = 0,

        get_waiters      = {},
        get_waiters_head = 1,
        get_waiters_tail = 1
    }

    setmetatable(obj, db_pool)

    lunet.spawn(function ()
        local conn = obj:get(true)
        local success, err = pcall(init, conn)
        if not success then
            print("[luhtp.db_pool] Error init pool: " .. tostring(err))
        end

        obj.initialized = true
        obj:free(conn)

        local waiters = obj.waiters
        if waiters then
            for i = 1, obj.waiters_count do
                success, err = coroutine.resume(waiters[i])
                if not success then
                    print("[luhtp.db_pool] Error resume waiters: " .. tostring(err))
                end
            end
            obj.waiters = nil
            obj.waiters_count = nil
        end
    end)

    return obj
end

function db_pool:get(no_wait)
    if not no_wait and not self.initialized then
        local count = self.waiters_count + 1
        self.waiters_count = count
        self.waiters[count] = coroutine.running()
        coroutine.yield()
    end

    while true do
        local count = self.count
        if count > 0 then
            local item = self.items[count]
            self.items[count] = nil
            self.count = count - 1
            return item
        end

        if not self.max or self.total_count < self.max then
            if self.create then
                local obj = self:create()
                if obj then
                    if self.meta then
                        obj = setmetatable(obj, self.meta)
                    end
                    self.total_count = self.total_count + 1
                    return obj
                end
            end
        end

        if no_wait then
            return nil
        end

        local tail = self.get_waiters_tail
        self.get_waiters[tail] = coroutine.running()
        self.get_waiters_tail = tail + 1

        coroutine.yield()
    end
end

function db_pool:free(item, is_close)
    if not item then return end

    if is_close or (self.max and self.count >= self.max) then
        self.total_count = self.total_count - 1
        return self.close(item)
    end

    local count = self.count
    count = count + 1
    self.items[count] = item
    self.count = count

    if self.get_waiters_head < self.get_waiters_tail then
        local head = self.get_waiters_head
        local co = self.get_waiters[head]

        self.get_waiters[head] = nil
        self.get_waiters_head = head + 1

        if self.get_waiters_head == self.get_waiters_tail then
            self.get_waiters_head = 1
            self.get_waiters_tail = 1
        end

        local success, err = coroutine.resume(co)
        if not success then
            print("[luhtp.db_pool] Error resume get_waiters: " .. tostring(err))
        end
    end
end

function db_pool:close()
    for i = 1, self.count do
        self.close(self.items[i])
        self.items[i] = nil
    end
    self.count = 0
    self.total_count = 0
end

return db_pool