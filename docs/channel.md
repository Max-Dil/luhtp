# luhtp.channel

Named message channels for passing values between coroutines and threads. A channel is identified by its name. Every call to `channel.create` with the same name returns the same channel, in the same thread or in any other thread.

```lua
local channel = require("luhtp.channel")
```

## Quick start

```lua
local luhtp = require("luhtp")
local channel = require("luhtp.channel")

local ch, err = channel.create("jobs")
if not ch then
  print(err)
  return
end

luhtp.spawn(function()
  while true do
    local job, derr = ch:demand()
    if not job then
      print("stop:", derr)
      break
    end
    print("job:", job)
  end
end)

ch:push("first")
ch:push("second")
```

## Functions

### channel.create(name)

Creates a channel with the given name, or returns the existing channel with that name.

**Parameters**

- `name` (string): channel name. Must be a string. Raises an error otherwise.

**Returns**

- `channel` object on success.
- `nil, error` on failure.

```lua
local ch, err = channel.create("main:thread:1")
```

### Channel:push(data)

Sends a value without waiting. The value is delivered at once to a waiting `demand` or `supply` call if one exists. Otherwise the value is stored in the channel queue.

**Parameters**

- `data`: value to send. Supported types: `nil`, boolean, number, string.

**Returns**

- `nil` on success.
- An error string on failure.

`push` can be called from any code, including outside a coroutine.

```lua
ch:push("hello")
ch:push(42)
```

### Channel:pop()

Takes the oldest stored value without waiting.

**Returns**

- `data, nil` if a value was taken.
- `nil, "channel empty"` if the queue is empty and the channel is open.
- `nil, "channel closed"` if the channel is closed.

If a `nil` value was pushed, `pop` returns `nil, nil`. Check the second value to tell the cases apart.

`pop` can be called from any code.

```lua
local data, err = ch:pop()
if data == nil and err == "channel empty" then
  -- nothing to read yet
end
```

### Channel:demand()

Waits for a value and returns it. The waiting coroutine is paused. The event loop keeps running.

If a value is already stored, `demand` returns it at once.

**Returns**

- `data, nil` when a value arrives.
- `nil, "channel closed"` if the channel is closed while waiting, or was already closed.

Must be called inside a coroutine, for example inside `luhtp.spawn`. Calling it outside a coroutine raises an error.

```lua
luhtp.spawn(function()
  local data, err = ch:demand()
  if data then
    print(data)
  else
    print(err)
  end
end)
```

### Channel:supply(data)

Sends a value and waits until another side receives it, either through `demand` or `pop`. The sending coroutine is paused. The event loop keeps running.

**Parameters**

- `data`: value to send. Supported types: `nil`, boolean, number, string.

**Returns**

- `nil` when the value was received.
- An error string when the value was not received:
  - `"channel closed"` if the channel is closed.
  - `"channel cleared"` if `clear` was called before the value was received.

Must be called inside a coroutine. Calling it outside a coroutine raises an error.

```lua
luhtp.spawn(function()
  local err = ch:supply("task")
  if err then
    print("not delivered:", err)
  end
end)
```

### Channel:clear()

Removes all stored values. Coroutines waiting in `supply` receive `"channel cleared"`.

**Returns**

- `nil` on success.
- `nil, "channel is closed"` if the channel is closed.

```lua
ch:clear()
```

### Channel:close()

Closes the channel. After this call:

- Stored values are removed. Coroutines waiting in `supply` receive `"channel closed"`.
- Coroutines waiting in `demand` receive `nil, "channel closed"`.
- `push`, `pop`, `demand`, and `supply` fail with `"channel closed"`.
- The name is released. A later `channel.create` with the same name creates a new channel.

**Returns**

- `nil` on success.
- `"channel is closed"` if the channel was already closed.

```lua
ch:close()
```

### Channel:is_closed()

**Returns**

- `true` if `close` was already called on this object.
- `false` otherwise.

```lua
if not ch:is_closed() then
  ch:close()
end
```

## Delivery order

- Values are received in the order they were sent.
- Waiting receivers are served in the order they started waiting.
- Each value is received by exactly one receiver.

## Choosing between methods

| Method | Waits | Must be in coroutine | Typical use |
|---|---|---|---|
| `push` | No | No | Send without waiting |
| `pop` | No | No | Check for a value |
| `demand` | Yes | Yes | Consume values in a loop |
| `supply` | Yes | Yes | Send and confirm delivery |
| `clear` | No | No | Drop stored values |

## Values

| Lua type | Supported |
|---|---|
| `nil` | Yes |
| boolean | Yes |
| number | Yes |
| string | Yes |
| table, function, userdata, thread | No |

Values are copied when sent. A receiver gets its own copy.

Integer and fractional numbers are both supported. A number with an integer value is stored as an integer. Other numbers are stored as floating-point values.

Sending an unsupported type returns an error from `push` or `supply`.

## Threads

Channels are shared by name across all threads of the process. Two threads that call `channel.create` with the same name use the same channel.

```lua
local thread = require("luhtp.thread")
local channel = require("luhtp.channel")

local ch = assert(channel.create("worker:results"))

local t = assert(thread.create(function()
  local luhtp = require("luhtp")
  local channel = require("luhtp.channel")

  local out = assert(channel.create("worker:results"))
  luhtp.spawn(function()
    out:push("done")
    luhtp.sleep(100)
  end)
end))

luhtp.spawn(function()
  local msg = ch:demand()
  print("from worker:", msg)
end)
```

Each thread must create its own channel object with `channel.create`. Do not pass channel objects to another thread. Pass the name instead.

Create the channel in each thread before the first use. Calling `channel.create` in a thread does not require the other thread to be running.

## Lifetime

A `demand` or `supply` call keeps the event loop alive until it finishes. A worker that waits on a channel does not exit until the channel is closed or the value arrives.

To let a worker exit, close the channel it waits on, or send it a stop value that the loop checks.

```lua
luhtp.spawn(function()
  while true do
    local job, err = ch:demand()
    if not job then
      break
    end
    if job == "stop" then
      break
    end
    print(job)
  end
end)
```

## Errors

Methods on a closed channel object return `nil, "channel is closed"`. This message comes from the wrapper. The lower-level errors `"channel closed"` and `"channel cleared"` come from the channel itself.

Calling `demand` or `supply` outside a coroutine raises an error:
channel.demand must be called from coroutine


## Limitations

- `demand` and `supply` must run inside a coroutine.
- Do not call `demand` or `supply` inside `pcall`. The coroutine cannot yield inside `pcall` in LuaJIT.
- Tables and functions cannot be sent. Send an encoded string, for example JSON.
- Channels are not persistent. Stored values are lost when the process exits.
- Channel names are global for the process. Use a clear naming scheme, for example `"zone:12:events"`, to avoid collisions.

## Notes

- Use `pop` for polling and `demand` for event-driven code.
- Use `supply` when the sender must know that the value was received.
- Call `close` on a channel when no more values will be sent. This wakes all waiting receivers.