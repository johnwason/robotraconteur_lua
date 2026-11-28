# Limits and known gaps

What is not implemented, not tested, or deliberately left out. The project's
[`PROGRESS.md`](https://github.com/johnwason/robotraconteur_lua/blob/dev/PROGRESS.md) has the
details and the evidence behind each item.

## Not implemented

- **Pod and namedarray memories.** Numeric memories (single and multidimensional) work on both
  sides; memories of pods or namedarrays do not.
- **Object locks** (`RequestObjectLock` and friends).
- **A service calling a client's callbacks.** Clients can serve callbacks to services written in
  other languages ({lua}`robotraconteur.Client.setCallback`), but a Lua service cannot call them.
- **Error subnames and parameters** on exceptions.

None of these is used by the standard robot, camera or Reynard services.

## Transports

Only TCP (`rr+tcp://`) is tested, both as client and as server
({lua}`robotraconteur.Node.startTcpServer`). Other transports that RR core supports may work but are
not exercised by the test suite.

## Building and platforms

- Built and tested only through the project's container scripts on Linux x86_64. There are no
  prebuilt packages.
- RR core is pinned to release 1.3.1.

## Threading

- Each `lua_State` has one dispatch queue. Work for Lua runs only during
  {lua}`robotraconteur.step` or a waiting call on that state's thread.
- Work queued by remote peers is bounded: once 1,024 tasks are waiting, further requests to a Lua
  service and generator `Next` calls are refused with a "busy" error, and incoming events are
  dropped. Step often enough to keep up.
- Values nest at most 512 levels deep, RR core's own message limit.

## Sanitizers

The memory and thread sanitizer builds pass in CI. The thread sanitizer has one documented
suppression, for an RR core lock-order report in discovery that cannot deadlock.
