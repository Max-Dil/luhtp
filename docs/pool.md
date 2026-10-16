# luhtp.pool

Object pool for reusing Lua tables. Use it to avoid creating and garbage collecting many short-lived tables, for example per-request data in a game server.

A pool stores freed tables and hands them out again. A pool is a plain Lua object. It is not thread-safe, so create one pool per thread.

```lua
local pool = require("luhtp.pool")
```

## Quick start

```lua
local pool = require("luhtp.pool")

local players = pool:new(0, 8)

local p = players:get()
p.id = 42
p.name = "Max"
p.gold = 100

-- use p ...

players:free(p)
```

## Functions

### pool:new(asize, tsize, meta)

Creates a new pool.

**Parameters**

- `asize` (integer): array size hint for new tables. Default: `0`.
- `tsize` (integer): hash size hint for new tables. Default: `0`.
- `meta` (table): metatable set on every new table created by the pool. Optional.

**Returns**

- `pool` object.

The size hints only preallocate memory. They do not limit the table size.

```lua
local players = pool:new(0, 8)
local vectors = pool:new(3, 0, { __tostring = function(v) return "vec" end })
```

### pool:get()

Returns a table from the pool.

If the pool has a free table, it returns that table. Otherwise it creates a new one.

**Returns**

- `table`. The table is empty when it comes from the pool.

If the pool has a metatable (`meta`), new tables get it. Reused tables keep the metatable they had when created.

```lua
local item = players:get()
```

### pool:free(item)

Returns a table to the pool. The table is cleared with `table.clear` before it is stored.

**Parameters**

- `item` (table): table to return.

After `free`, do not use the table. Its contents are removed, and the same table can be returned by the next `get`.

```lua
players:free(item)
```

## Behavior

- `get` and `free` run in constant time.
- The pool has no size limit. It keeps every freed table until the program ends, so the memory used stays at the peak number of tables in use.
- `free` does not check its argument. Pass only tables that came from `get`.
- Freeing the same table twice stores it twice. The next two `get` calls then return the same table. Do not do this.
- `free` clears only the table's own fields. Nested tables are not cleared. If an item holds a nested table, clear it yourself before `free`, or do not store nested tables in pooled items.

## Threads

Each thread has its own Lua state, so each thread needs its own pool. Do not pass pooled tables between threads. Use `luhtp.channel` to send data.

```lua
local thread = require("luhtp.thread")

local t = assert(thread.create(function()
  local pool = require("luhtp.pool")
  local jobs = pool:new(0, 4)

  local job = jobs:get()
  job.id = 1
  -- process job ...
  jobs:free(job)
end))

t:wait()
```

## Limitations

- Not thread-safe. Use one pool per thread.
- No size limit and no shrinking.
- Tables are cleared, not checked. Stale fields are removed, but nested tables are not.

## Notes

- Use `new` with size hints that match the real data. For a record with 4 array fields and 6 named fields, use `pool:new(4, 6)`.
- Create the pool once at startup and reuse it for the life of the process.
- Pool tables that have a metatable, such as game entities with methods, by passing `meta` to `new`.