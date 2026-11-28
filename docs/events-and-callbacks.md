# Events and callbacks

Events and callbacks arrive on RR threads. The binding queues them, and they run on the Lua thread
during {lua}`robotraconteur.step`, {lua}`robotraconteur.sleep` or any other waiting call. A script
must keep stepping or waiting for them to run.

## Events

```lua
local id = c:addEventListener("new_message", function(msg)
  print("New message: " .. msg)
end)
-- ...
c:removeEventListener(id)
```

A listener receives the event's arguments, and only events that arrive after it is added. Every
listener for an event runs. If one raises, the error is raised again, after all of them have run,
by whatever ran them: `rr.step`, `rr.sleep` or a blocking call.

## Callbacks

A callback member is a function the *service* calls on the client:

```lua
c:setCallback("ask_operator", function(question)
  return question .. "? yes"
end)
c:setCallback("ask_operator", nil) -- clear it
```

The return value is the reply, and an error raised in the function is sent back to the service.
The RR thread that delivered the request waits for the reply, up to the node's request timeout. A
state that does not step in time makes the service's call fail with a timeout ("is rr.step being
called?").
