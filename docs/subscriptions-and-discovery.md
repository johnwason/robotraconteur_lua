# Subscriptions and discovery

## Discovery

Nodes created by the binding listen for TCP discovery announcements.
{lua}`robotraconteur.Node.findServiceByType` searches for services of a root object type:

```lua
local found = rr.defaultNode():findServiceByType("com.robotraconteur.robotics.robot.Robot", 5)
for _, s in ipairs(found) do
  print(s.name, s.nodeName, s.urls[1])
end
```

It blocks for the whole timeout (default 5 s), searches `rr+tcp` only, and returns an empty list
when nothing is found. Each result is a {lua}`robotraconteur.ServiceInfo` table.

## Subscriptions

A subscription keeps clients connected in the background, and reconnects after a failure:

```lua
local sub = node:subscribeService("rr+tcp://localhost:2355?service=robot")
-- or every service of a type that discovery finds:
local sub = node:subscribeServiceByType("com.robotraconteur.robotics.robot.Robot")

local c = sub:getDefaultClientWait(5)   -- blocks until a client is connected
print(c:getProperty("speed"))
```

- {lua}`robotraconteur.Subscription.getDefaultClient` raises `ConnectionException` if none is
  connected; {lua}`robotraconteur.Subscription.getConnectedClients` lists them all.
- Clients from a subscription are not roots (`isRoot()` is `false`) and cannot be closed; close the
  subscription instead.

### Wire and pipe subscriptions

```lua
local ws = sub:subscribeWire("robot_state")
local ok, state = ws:tryGetInValue()      -- latest value from any connected client
ws:setOutValueAll(v)                      -- to every connected wire

local ps = sub:subscribePipe("frames")
while ps:available() > 0 do handle(ps:receivePacket()) end
```

Pass a service path as the second argument to follow a member of a sub-object. A subscription
with a service path can only read, not send.

Subscription filters and service-info subscriptions are not implemented.
