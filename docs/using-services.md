# Using services

## Connecting

```lua
local rr = require("robotraconteur")
local c = rr.connectService("rr+tcp://localhost:2355?service=robot")
```

{lua}`robotraconteur.connectService` uses this state's default node;
{lua}`robotraconteur.Node.connectService` connects with a node you created. Both block until the
connection is made (or fails), while running queued work. For a service that requires a login,
pass credentials:

```lua
local c = node:connectService(url, { username = "alice", credentials = { password = "secret" } })
```

The client receives the service's definitions when it connects, and every later call is checked
against them. A misspelled member raises `MemberNotFound`, and a wrong argument count or type
raises before anything is sent.

{lua}`robotraconteur.Client.close` disconnects. Only the root object can be closed, and closing
it twice is harmless. Any use of a closed client raises `client has been closed`.

## Properties and functions

```lua
local v = c:getProperty("speed")
c:setProperty("speed", 1.5)

local r = c:callFunction("drive", 200, 1000)  -- returns the function's value
c:callFunction("stop")                         -- a void function returns nothing
```

The number of arguments must match the definition exactly (`function 'drive' takes 2 arguments,
got 1`). Generator functions are called with {lua}`robotraconteur.Client.callGenerator` instead;
see [Generators and memories](generators-and-memories.md).

## Objrefs

Sub-objects are reached with {lua}`robotraconteur.Client.getObjRef`, with an index for an indexed
objref. The result is another client, of the objref's type:

```lua
local arm = c:getObjRef("arm")
local kid = c:getObjRef("kids", 7)      -- objref Child{int32} kids
local tool = c:getObjRef("tools", "gripper") -- objref Tool{string} tools
print(kid:getType(), kid:isRoot())      -- "experimental.example.Child", false
```

## Types, enums and constants

Values convert according to the member's declared type; see [Value types](value-types.md). A few
calls read the definitions directly:

- {lua}`robotraconteur.Client.newStructure` returns a struct, pod or namedarray with every field at
  its default, ready to fill in and send.
- {lua}`robotraconteur.Client.getEnum` returns an enum's values by name. Enum values can also be
  passed by name: `c:setProperty("command_mode", "halt")`.
- {lua}`robotraconteur.Client.getConstants` returns the constants of a service definition.
- {lua}`robotraconteur.Client.getServiceAttributes` returns the attributes the service was
  registered with.

From the standard robot example:

```lua
local robot_const = c:getConstants("com.robotraconteur.robotics.robot")
local halt_mode = robot_const.RobotCommandMode.halt
local cmd = c:newStructure("com.robotraconteur.robotics.robot.RobotJointCommand")
cmd.seqno = 1
cmd.command = rr.array("double", { 0, 0, 0, 0, 0, 0 })
```

## Errors

Errors are Lua errors whose message is a string with the script location, the RR error name and
the message:

```text
robot.lua:12: RobotRaconteur.InvalidArgument: speed out of range
```

Catch them with `pcall`:

```lua
local ok, err = pcall(c.callFunction, c, "drive", 200, 1000)
if not ok and err:find("RobotRaconteur.InvalidArgument", 1, true) then
  -- ...
end
```

A service's own error types keep their qualified names, for example
`experimental.example.MotorFault: ...`. Error subnames and parameters are not available; see
[Limits](limits.md).
