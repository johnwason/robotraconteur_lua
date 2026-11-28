# Generators and memories

## Generators

A generator function returns a generator, which produces values one `next` at a time:

```lua
local g = c:callGenerator("count", 3)     -- function int32{generator} count(int32 n)
print(g:next(), g:next(), g:next())       -- 1 2 3
local ok = g:tryNext()                    -- false: the generator has finished
```

- {lua}`robotraconteur.Generator.next` raises `RobotRaconteur.StopIteration` at the end, and on
  every later call. {lua}`robotraconteur.Generator.tryNext` returns `false` instead.
- A generator with a parameter (`double{generator} running_sum(double{generator} x)`) takes the
  value in `next`: `g:next(1.5)`.
- {lua}`robotraconteur.Generator.nextAll` collects every remaining value (generators without a
  parameter only).
- {lua}`robotraconteur.Generator.close` ends a generator normally and
  {lua}`robotraconteur.Generator.abort` aborts it.

Every generator method blocks, while running queued work. Trajectory execution in the standard
robot example is a generator; see
[`robot_client_trajectory.lua`](https://github.com/johnwason/robotraconteur_lua/blob/dev/examples/standard_devices/robot/robot_client_trajectory.lua).

## Memories

A memory member is a large array the service holds and the client reads or writes in parts:

```lua
local m = c:getMemory("buf")              -- memory double[] buf
print(m:type(), m:length())
local part = m:read(1, 4)                 -- elements 1..4, as an rr.array
m:write(5, { 1, 2, 3 })

local g = c:getMemory("grid")             -- memory int32[*] grid
print(table.concat(g:dims(), "x"))
local block = g:read({ 1, 1 }, { 2, 2 })  -- a 2x2 corner
g:write({ 2, 2 }, rr.multidim("int32", { 1, 2 }, { 7, 8 }))
```

Positions are 1-based. Only numeric, `bool` and complex memories are supported; pod and namedarray
memories are not ([Limits](limits.md)).

```{note}
Client memory calls go through RR core's synchronous memory requests. They block the Lua thread
**without** running queued work while they wait.
```
