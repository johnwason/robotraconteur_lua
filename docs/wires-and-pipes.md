# Wires and pipes

Wires carry a latest value; pipes carry a stream of packets. Their traffic is handled in native
code and buffered there, so high-rate streams never wait for Lua. Lua reads the latest value or
the queued packets when it gets to them.

## Wires

Read or write a wire once, without connecting:

```lua
local state = c:peekWireInValue("robot_state")
c:pokeWireOutValue("position_command", cmd)
```

For a stream, connect:

```lua
local w = c:connectWire("robot_state")
-- in the step loop:
local ok, state = w:tryGetInValue()
if ok then use(state) end
w:setOutValue(cmd)       -- for a wire the client writes
w:close()
```

- {lua}`robotraconteur.WireConnection.getInValue` raises `ValueNotSet` when there is no value yet
  (or it expired); {lua}`robotraconteur.WireConnection.tryGetInValue` returns `false` instead, or
  `true, value`.
- Lifespans (`setInValueLifespan`, `setOutValueLifespan`) make a value expire after a time;
  negative means never.
- {lua}`robotraconteur.WireConnection.addValueChangedListener` runs a function on the Lua thread
  when a new value arrives. Notifications are coalesced: the listener sees the latest value, not
  every value.

`connectWire` reads the wire's current value once after connecting, so the first value is
available even though RR core drops the service's initial value (an upstream issue, see
[the proposal](upstream-proposals/wire-initial-value-before-connect-reply.md)).

## Pipes

```lua
local p = c:connectPipe("frames")
p:sendPacket(packet)                  -- blocks until sent
while p:available() > 0 do
  local frame = p:receivePacket()
  -- ...
end
p:close()
```

- {lua}`robotraconteur.PipeEndpoint.receivePacket` raises when no packet is waiting;
  {lua}`robotraconteur.PipeEndpoint.tryReceivePacket` returns `false` or `true, packet`.
- {lua}`robotraconteur.PipeEndpoint.addPacketReceivedListener` runs a function with no arguments
  when packets arrive. It is coalesced, so drain every waiting packet in it.

## Subscriptions

To follow a wire or pipe on whichever service a subscription is connected to, use
{lua}`robotraconteur.Subscription.subscribeWire` and
{lua}`robotraconteur.Subscription.subscribePipe`; see
[Subscriptions and discovery](subscriptions-and-discovery.md).
