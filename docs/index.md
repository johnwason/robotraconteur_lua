# Robot Raconteur for Lua

A [Robot Raconteur](https://github.com/robotraconteur/robotraconteur) (RR) client and service
binding for Lua 5.4 and LuaJIT 2.1, built for **embedded Lua hosts**: simulators, game engines and
other programs where Lua runs on the host's own thread and the host calls into the script once per
frame. It is a C++ module on top of RR core, the same library the Python, MATLAB and C# bindings use.

```{warning}
**An AI-generated experiment.** Nearly all of the code, tests and documentation were written by an
AI coding agent (Claude, through Claude Code) working from a written plan, with a human owner
directing scope and reviewing every push. It has not been used in production. Treat it as a
research prototype; see the
[README](https://github.com/johnwason/robotraconteur_lua#how-this-was-generated) for how it was
built and tested.
```

```lua
local rr = require("robotraconteur")

local c = rr.connectService("rr+tcp://localhost:29200?service=reynard")
c:addEventListener("new_message", function(msg) print("New message: " .. msg) end)

c:callFunction("teleport", 0.1, -0.2)
c:setProperty("color", { 1, 0, 0 })
print(c:getProperty("color"))

rr.sleep(1) -- waits while still delivering events and callbacks
c:close()
```

The API is explicit: members are reached by name, `c:getProperty("speed")` and
`c:callFunction("drive", 200, 1000)`, and types come from the service definition at run time, so
there is no generated code. Lua only ever runs on the thread that calls {lua}`robotraconteur.step`
(or a waiting call such as {lua}`robotraconteur.sleep`); Robot Raconteur's own threads queue work for it.

```{toctree}
:maxdepth: 2
:caption: Guide

getting-started
using-services
value-types
events-and-callbacks
wires-and-pipes
generators-and-memories
async
subscriptions-and-discovery
services
embedding
limits
```

```{toctree}
:maxdepth: 2
:caption: Reference

api
```

```{toctree}
:maxdepth: 1
:caption: Internals

lending-nodes
upstream-proposals/threadpool-shutdown-pending-handlers
upstream-proposals/wire-initial-value-before-connect-reply
```
