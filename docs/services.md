# Services

A Lua script can serve objects too. Properties and functions are answered by Lua handlers.
Events, wires, pipes, memories and objrefs are served in native code, so their traffic never waits
for Lua.

## A complete service

The examples on this page follow the project's server test (`tests/server/test_server.lua`),
whose definition is:

```text
service experimental.lua_server_test

stdver 0.10

struct Point
    field double x
    field double y
end

object Root
    property double speed
    property string name [readonly]
    function double add(double a, double b)
    function int32{generator} count(int32 n)
    event moved(Point p, double t)
    objref Child{int32} kids
    wire double[] state [readonly]
    wire double[] command [writeonly]
    pipe double[] frames
    memory double[] buf
end

object Child
    property int32 id
end
```

```lua
local rr = require("robotraconteur")

local node = rr.createNode{ name = "experimental.lua_server" }
node:registerServiceType(DEF)          -- the definition text above
local port = node:startTcpServer(2355) -- 0 picks a free port

local state = { speed = 1.5 }
local svc = node:registerService("svc", "experimental.lua_server_test.Root", {
  getProperty = function(name)
    if name == "name" then return "lua service" end
    return state[name]
  end,
  setProperty = function(name, value)
    if name == "speed" and value < 0 then error("speed must not be negative") end
    state[name] = value
  end,
  callFunction = function(name, ...)
    if name == "add" then local a, b = ...; return a + b end
    if name == "count" then
      local n, i = ..., 0
      return function()
        i = i + 1
        if i > n then error(rr.StopIteration) end
        return i
      end
    end
  end,
})

while true do
  rr.step(0.001)   -- requests are answered here
end
```

Clients connect with `rr+tcp://localhost:2355?service=svc`.

## Handlers

The handlers table ({lua}`robotraconteur.ServiceHandlers`) has up to three functions, called
without `self`:

| Handler | Called for | Returns |
|---|---|---|
| `getProperty(name)` | a property read | the value |
| `setProperty(name, value)` | a property write | nothing |
| `callFunction(name, ...)` | a function call | the return value |

- Requests are queued and run on the Lua thread during {lua}`robotraconteur.step` or a waiting
  call. A state that does not step does not answer.
- Values are checked against the member's type on the way in and out. Read-only and write-only
  properties are enforced before Lua runs.
- A Lua error reaches the client as `RobotRaconteur.OperationFailed` with the error text. A Lua
  service cannot raise a custom RR error type.
- A missing handler gives the client `MemberNotFound`. The table is read on every request, so
  handlers can be replaced while the service runs.
- At most 1,024 remote requests are queued per state; beyond that clients get a "busy" error.

### Generators

For a generator function, `callFunction` returns either a function, called for each `Next`
(with the client's parameter, if the generator takes one), or a table whose `next`, `close` and
`abort` functions are called with the table as `self`:

```lua
if name == "running_sum" then          -- double{generator} running_sum(double{generator} x)
  local sum = 0
  return {
    next = function(self, x) sum = sum + x; return sum end,
    close = function(self) end,
    abort = function(self) end,
  }
end
```

`error(rr.StopIteration)` ends the iteration; any other error fails the client's `next`.

## Events

```lua
svc:fireEvent("moved", { x = 3, y = 4 }, 0.5)
```

{lua}`robotraconteur.Service.fireEvent` sends to every connected client and does not block.

## Objrefs

Sub-objects are declared up front with {lua}`robotraconteur.Service.addObjRef`, each with its own
handlers, and kept in a native registry:

```lua
local function child(id)
  return { getProperty = function(name) if name == "id" then return id end end }
end
svc:addObjRef("kids", 7, "Child", child(7))  -- objref Child{int32} kids
```

A client asking for a child that was not added gets `ObjectNotFound`. The returned
{lua}`robotraconteur.Service` serves the child's own events, wires and further objrefs.

## Wires

```lua
local out = svc:wireBroadcaster("state")   -- service to clients
out:setOutValue({ 1, 2, 3 })

local cmd = svc:wireReceiver("command")    -- clients to service
local ok, v = cmd:tryGetInValue()
```

A broadcaster sends the latest value to every connected client; a receiver keeps the latest value
any client sent. Values set before any client connects are kept. See
{lua}`robotraconteur.ServiceWire`.

## Pipes

```lua
local p = svc:pipe("frames")
p:sendPacket({ 1, 2 })                     -- to every connected endpoint
while p:available() > 0 do
  local packet = p:receivePacket()          -- from any endpoint
end
```

## Memories

```lua
local buf = svc:memory("buf", rr.array("double", 10))
buf:write(1, { 1, 2, 3 })
```

The memory is served from a copy of the initial array, of exactly the member's element type;
clients read and write it without Lua running.

## Attributes and authentication

```lua
local users = "alice " .. rr.passwordHash("secret") .. " objectlock\n"
local sec = node:registerService("secure", "experimental.lua_server_test.Child", handlers, {
  users = users,                                -- password file text; enables authentication
  attributes = { description = "a Lua service", version = rr.varvalue("int32", 3) },
})
```

- `users` holds password-file text, one `name md5hash privileges` line per user, with hashes from
  {lua}`robotraconteur.passwordHash`. Clients then connect with
  `{ username = "alice", credentials = { password = "secret" } }`.
- `policies` adds security policy entries; it is used only with `users`.
- Attributes (also {lua}`robotraconteur.Service.setAttributes`) are strings, arrays or
  {lua}`robotraconteur.varvalue` numbers.

{lua}`robotraconteur.Service.close` stops serving. Closing the `lua_State`, or shutting down the
node, closes its services, even with clients connected.
