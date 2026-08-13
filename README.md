# Luhtp

A high-performance coroutine-based http library for LuaJIT, built on top of lunet.

[![License](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Language](https://img.shields.io/badge/Language-C%2BLuaJIT-green.svg)]()

## Modules

### Core Module (`luhtp`)
- `spawn(func)`: Create and run a new coroutine (lunet.spawn)
- `sleep(ms)`: Suspend coroutine for specified milliseconds (lunet.sleep)
- `close`: Close luhtp modules

### Server Module (`luhtp.server`)
- `new(self, host, port, is_reuse_port)`: Create http server
- `use(self, middleware_fn)`: Create new middleware
- `get(self, path, handler)`: Create GET request
- `post(self, path, handler)`: Create POST request
- `delete(self, path, handler)`: Create DELETE request
- `patch(self, path, handler)`: Create PATCH request
- `head(self, path, handler)`: Create HEAD request
- `options(self, path, handler)`: Create OPTIONS request
- `group(self, path, handler)`: Create router
- `listen(self, host, port, reuse_port)`: Launch HTTP server
- `close(self)`: Close HTTP server

### Middleware Module (`luhtp.middleware`)
- `use(self, fn)`: Add new middleware
- `run(self, req, res)`: Launch middleware

### Router Module (`luhtp.router`)
- `add_route(self, method, path, handler)`
- `find_route(self, method, path)`
- `get(self, path, handler)`: Create GET request
- `post(self, path, handler)`: Create POST request
- `delete(self, path, handler)`: Create DELETE request
- `patch(self, path, handler)`: Create PATCH request
- `head(self, path, handler)`: Create HEAD request
- `options(self, path, handler)`: Create OPTIONS request
- `group(self, prefix)`

### Utils Module (`luhtp.util`)
- `url_decode(str)`
- `parse_query_string(query, out_table)`
- `trim(str)`
- `get_file_extension(filename)`
- `file_exists(path)`

### Pool Module (`luhtp.pool`)
- `new(asize, tsize, max_size, meta)`
- `get()`
- `free(item)`

### Server-Client Module
- `new(server, client_tcp)`
- `process(request_string)`
- `getpeername()`
- `close()`

### Logs Module (luhtp.logs)
- `write(level, message)`
- `close()`
- `is_debug`

### Signals Module (luhtp.signals)
- `wait(name)`: INT, TERM, HUP, QUIT (lunet.signal.wait)
- `register(name, callback)`

## Objects

### Server ('luhtp.server:new()')
- `host`
- `port`
- `running`
- `__tcp`: lunet socket
- `__middleware`: Middleware object
- `__router`: Router object
- `__client_pool`: Pool object

### Middleware ('luhtp.middleware:new()')
- `stack`: turning functions

### Router ('luhtp.router:new()')
- `routes`: get, post, put... requests
- `groups`: routers
- `_params`: cache params

### Pool ('luhtp.pool:new(asize, tsize, max_size, meta)')
- `asize`: array size
- `tsize`: table size
- `max`: max pool size
- `count`: current pool size
- `items`: pool items
- `meta`: meta table

### Request ('luhtp.request.parse(raw_request, client_data, req)')
- `headers`
- `params`
- `query`
- `client_data`: Server-Client object
- `raw`
- `body`
- `method`
- `request_line`
- `path`

### Response ('luhtp.response:new()')
- `status_code`
- `headers`
- `body`

### Server-Client
- `host`
- `port`
- `__server`: Server object
- `__tcp`: lunet socket

### Simple HTTP Server

```lua
local luhtp = require("luhtp.init")

local server = luhtp.server:new()

server:get("/", function (req, res, client)
    res:send("Hello, world!")
end)

server:listen("127.0.0.1", 8080)
```

### Signals
```lua
local luhtp = require("luhtp.init")

local server = luhtp.server:new()

server:get("/", function (req, res, client)
    res:send("Hello, world!")
end)

local shutdown = function (success, err)
    if success then
        print("Server shutdown")
        server:close()
        luhtp:close()
        os.exit()
    else
        print("Server shutdown error", err)
    end
end

luhtp.signal.register("INT",  shutdown)
luhtp.signal.register("TERM", shutdown)
luhtp.signal.register("HUP",  shutdown)
luhtp.signal.register("QUIT", shutdown)

server:listen("127.0.0.1", 8090, true)
```

## Build
```bash
# Install dependencies
sudo apt update
sudo apt install build-essential cmake libluajit-5.1-dev libuv1-dev

# Build
chmod +x build.sh
./build.sh
```

## Usage

Run main.lua script

```bash
./run
```

## Acknowledgments
- [lunet](https://github.com/Max-Dil/lunet.git)
- [cjson](https://github.com/mpx/lua-cjson.git)