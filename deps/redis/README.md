=============================================================================
                          LUNET REDIS - DOCUMENTATION
=============================================================================

Overview
--------
The `redis` module provides an asynchronous, non-blocking Redis client for 
the Lunet/Luhtp framework. It uses `hiredis` for parsing and `libuv` for 
background thread processing.

Since operations run in background threads and yield the current execution state, 
ALL functions interacting with Redis must be called inside a spawned coroutine 
(e.g., inside `luhtp.spawn`).


=============================================================================
                            MODULE FUNCTIONS
=============================================================================

require("redis")
----------------
Loads the Redis module.

redis.open([host], [port], [timeout_ms])
----------------------------------------
Opens a new connection to the Redis server.

Arguments:
  * host       (string, optional): Redis server host. Default: "127.0.0.1".
  * port       (number, optional): Redis server port. Default: 6379.
  * timeout_ms (number, optional): Connection timeout in milliseconds. Default: 1500.

Returns:
  * On success: Returns a `redis_connection` userdata object.
  * On failure: Returns `nil` and an error string.

Example:
  local conn, err = redis.open("127.0.0.1", 6379, 2000)
  if not conn then
      print("Failed to connect:", err)
  end


=============================================================================
                      CONNECTION OBJECT METHODS
=============================================================================

conn:command(cmd_name, [arg1, arg2, ...])
-----------------------------------------
Executes a Redis command. 

Arguments:
  * cmd_name (string): The Redis command to execute (e.g., "SET", "GET", "HMGET").
  * arg1, ... (any, optional): Arguments for the command. Numbers and other 
    types will be automatically converted to strings (via `__tostring`).

Returns:
  * On success: The parsed Redis reply. The Lua type depends on the Redis 
    return type (see "Data Type Mappings" below).
  * On failure: Returns `nil` followed by an error string.

Example:
  local res, err = conn:command("SET", "my_key", 123)
  local val, err = conn:command("GET", "my_key")


conn:close()
------------
Safely closes the Redis connection and frees allocated resources. It is safe to 
call this multiple times (subsequent calls will be ignored). Garbage collection 
(`__gc`) will also close the connection automatically if it falls out of scope, 
but explicit closing is recommended when used in connection pools.

Returns:
  * true (boolean).


=============================================================================
                          DATA TYPE MAPPINGS
=============================================================================
The underlying `hiredis` replies are automatically mapped to Lua types:

* REDIS_REPLY_STRING  -> Lua string
* REDIS_REPLY_STATUS  -> Lua string (e.g., "OK", "QUEUED")
* REDIS_REPLY_INTEGER -> Lua number (integer)
* REDIS_REPLY_NIL     -> Lua nil
* REDIS_REPLY_ERROR   -> Returns `nil, "Error message"`
* REDIS_REPLY_ARRAY   -> Lua table (indexed from 1). Nested arrays are 
                         parsed as nested Lua tables (useful for `EXEC`, 
                         `ZRANGE`, `HGETALL`, etc.).


=============================================================================
                  USAGE EXAMPLE WITH LUHTP DB POOL
=============================================================================
It is highly recommended to use the connection pool provided by `luhtp` to 
manage Redis connections efficiently across multiple coroutines.

local luhtp = require("luhtp.init")
local redis = require("redis")

luhtp.spawn(function()
    -- Initialize a pool with 16 connections
    local conn_pool = luhtp.db_pool:new(
        function (conn) end,                 -- on_init
        function ()                          -- on_create
            return redis.open("127.0.0.1", 6379, 1500)
        end,
        function (conn) conn:close() end,    -- on_close
        16                                   -- max pool size
    )

    -- Acquire a connection from the pool
    local conn = conn_pool:get()
    
    -- Execute commands
    conn:command("SET", "session:1", "active")
    local status = conn:command("GET", "session:1")
    
    -- Return the connection to the pool
    conn_pool:free(conn)
end)