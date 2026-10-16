# luhtp.thread

Runs a Lua function in a separate OS thread. Each thread has its own Lua state and its own event loop.

```lua
local thread = require("luhtp.thread")
```

## Quick start

```lua
local thread = require("luhtp.thread")

local t, err = thread.create(function(name, age)
  print(name, age)
end, "Max", 70)

if not t then
  print(err)
  return
end

local err2 = t:wait()
if err2 then
  print("worker error:", err2)
end
```

## Functions

### thread.create(func, ...)

Starts `func` in a new thread and passes the extra arguments to it.

**Parameters**

- `func` (function): the function to run in the thread. Must not use upvalues.
- `...`: arguments for `func`. Supported types: `nil`, boolean, number, string.

**Returns**

- `thread` object on success.
- `nil, error` on failure.

Raises an error if `func` is not a function.

```lua
local t, err = thread.create(function()
  print("hello from worker")
end)
```

### Thread:wait()

Blocks the calling thread until the worker finishes. Then releases the thread object.

**Returns**

- `nil` if the worker finished without errors.
- An error string if the worker failed.
- `nil, "thread is closed"` if the thread was already closed.

Do not call `wait` from a coroutine that must keep the event loop running. The call blocks the whole loop.

```lua
local err = t:wait()
if err then
  print("worker error:", err)
end
```

### Thread:close()

Blocks until the worker finishes, then releases the thread object. `close` does not stop the worker. It only waits for it.

**Returns**

- `nil` on success.
- An error string if the worker failed.
- `"thread is closed"` if the thread was already closed.

```lua
t:close()
```

### Thread:is_closed()

**Returns**

- `true` if `wait` or `close` was already called.
- `false` otherwise.

```lua
if not t:is_closed() then
  t:close()
end
```

## Lifetime

A worker runs until both of these are true:

- The function has returned.
- The worker has no pending work. This includes timers from `luhtp.sleep`, pending `channel.demand` calls, and other active operations.

The worker stops only when its work is done. There is no way to force it to stop.

If a thread object is garbage collected without `close` or `wait`, the worker keeps running. Its resources are freed when it finishes.

## Errors

Errors inside the worker do not stop the main program. They are printed to `stderr` with the prefix `[luhtp.thread]`. The same message is returned by `wait` and `close`.

Errors that can happen in the worker:

- The function fails to load.
- The function raises an error.
- The event loop cannot be closed cleanly because of active handles.

## Arguments and upvalues

Arguments are copied into the worker. Supported types:

| Lua type | Passed as |
|---|---|
| `nil` | `nil` |
| boolean | boolean |
| number | number |
| string | string |

Tables, functions, userdata, and threads are not supported. `create` returns `nil, "unsupported argument type"` for them.

The function passed to `create` must not use upvalues. A function that refers to a local variable from the outer scope fails with `failed to dump function (upvalues not supported)`.

Global variables are available, but they are not shared. Each worker has its own globals.

## Using modules in a worker

The worker has a fresh Lua state. Load every module inside the function.

```lua
local thread = require("luhtp.thread")

thread.create(function()
  local luhtp = require("luhtp")
  local channel = require("luhtp.channel")

  local ch = channel.create("main:thread:1")
  luhtp.spawn(function()
    channel.push(ch, "hello")
  end)
end)
```

## Closing with `<close>`

Lua 5.4 can close a variable automatically with `local t <close> = ...`. LuaJIT does not support this syntax. Call `close` manually.

```lua
local t = assert(thread.create(function() end))
-- ...
t:close()
```

## Notes

- Use `channel` to send messages between threads. Do not share Lua values directly.
- Create a database pool inside each worker that needs one. Pools cannot be used across threads.
- Call `wait` or `close` in the main thread when you need the worker's result or error.