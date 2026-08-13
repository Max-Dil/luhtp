# Luhtp

A high-performance coroutine-based http library for LuaJIT, built on top of lunet.

[![License](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Language](https://img.shields.io/badge/Language-C%2BLuaJIT-green.svg)]()

## Modules

### Core Module (`luhtp`)
- `spawn(func)`: Create and run a new coroutine
- `sleep(ms)`: Suspend coroutine for specified milliseconds

### Server Module (`lunet.server`)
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

## Objects

### Server ('luner.server:new()')
- `host`
- `port`
- `running`
- `__tcp`: lunet socket
- `__middleware`: Middleware object
- `__router`: Router object
- `__client_pool`: Pool object