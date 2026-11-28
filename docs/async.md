# Async calls and the pump

## The pump

Lua states are not thread-safe, so Robot Raconteur's threads never call into Lua. Everything that
must run Lua (events, callbacks, wire and pipe listeners, async completions, and requests to
services this state serves) is queued for the state, and runs only when the Lua thread drains the
queue:

- {lua}`robotraconteur.step` runs queued work and returns at once. With no argument it runs what
  was queued when it was called; with a budget in seconds it runs until the queue is empty or the
  budget is used up. It returns the number of tasks it ran.
- {lua}`robotraconteur.sleep` waits for a time, running queued work as it arrives.
- Every blocking call waits the same way: it runs queued work until its own reply arrives. So a
  listener or a service handler can run in the middle of a `getProperty`.

An error raised by queued work propagates out of whatever ran it. `rr.step` raises the first one
and leaves later tasks queued.

A host calls `rr.step` once per frame; a plain script can call `rr.sleep` in its main loop:

```lua
while running do
  rr.step(0.001)     -- run up to 1 ms of queued work
  update()
end
```

### Limits on waiting

- Waits nest: a listener that makes a blocking call waits inside the outer wait. They nest at most
  8 deep (`blocking calls nested too deeply`).
- `rr.step` cannot be called from inside a task it is running.
- A blocking call times out after the node's request timeout (RR's default); there is no Lua API to
  change it.

## Async calls

The `async*` methods start an operation and return an *op* at once, without waiting:

- {lua}`robotraconteur.Client.asyncGetProperty`
- {lua}`robotraconteur.Client.asyncSetProperty`
- {lua}`robotraconteur.Client.asyncCallFunction`
- {lua}`robotraconteur.Node.asyncConnectService`

Their first argument is a handler (or `nil`), so the rest can be varargs:

```lua
c:asyncCallFunction(function(value, err)
  if err then print("failed: " .. err) else print("got", value) end
end, "add", 2, 3)
```

When the operation completes (on the Lua thread, during a step), the binding stores its value or
error, resumes any coroutine waiting in {lua}`robotraconteur.await`, then calls the handler as
`handler(value, err)`. `err` is `nil` on success; on failure `value` is `nil` and `err` is
`"ErrorName: message"`.

The op ({lua}`robotraconteur.Op`) can be polled with `op:isDone()` and read with `op:result()`,
which raises the operation's error if it failed. An op can be dropped; the operation still runs to
completion. There is no cancellation.

## Coroutines and `rr.await`

{lua}`robotraconteur.await` turns an op into a value. Inside a coroutine it yields until the op
completes, so many operations can be in flight from straight-line code:

```lua
local task = coroutine.wrap(function()
  local a = c:asyncGetProperty(nil, "speed")
  local b = c:asyncCallFunction(nil, "add", 1, 2)
  print(rr.await(a), rr.await(b))
end)
task()
while true do rr.step(0.001) end  -- the pump resumes the coroutine when each op completes
```

The pump resumes the coroutine with no values. Its first yield returns to whoever resumed it,
which matters for a host that runs its own coroutine scheduler. Outside a coroutine, `rr.await`
blocks like any other waiting call.
