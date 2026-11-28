# Embedding in a host

The binding is built for hosts that embed Lua: a simulator or game engine that owns the thread,
creates `lua_State`s, and calls into scripts once per frame.

## The model

- **Lua runs only on the host's thread.** RR's threads queue work for each state; the host's
  script drains the queue with {lua}`robotraconteur.step`. Nothing calls into Lua from another
  thread.
- **Stepping never waits.** `rr.step(budget)` runs at most about `budget` seconds of queued work
  and returns. Call it once per frame.
- **High-rate traffic stays native.** Wires, pipes, memories and objrefs are served and buffered
  in C++; Lua reads the latest value when it gets to it.

```lua
-- a scene script
local rr = require("robotraconteur")
local node = rr.createNode{ name = "experimental.sim_robot" }
-- ... register a service, set up wire broadcasters ...

function on_step()             -- the host calls this every simulation step
  rr.step(0.001)
  state_wire:setOutValue(read_state())
end
```

## Several states and nodes

Each `lua_State` has its own dispatch queue, its own default node, and owns the nodes it
creates. A state may create several nodes; one `rr.step` serves all of them. A host may run many
states, for example one per script.

**Closing a state** (simulation stop, script reload) is safe while RR threads are running: the
binding detaches that state's listeners, callbacks and services from every node, then shuts down
the nodes the state owns. Other states and nodes in the process are unaffected. The project's
`tests/host_sim` harness closes and recreates states mid-run, with live connections and services,
to check this.

## Linking

Two forms are built from the same code:

- the module `robotraconteur.so`, loaded with `require`;
- the static library `robotraconteur_lua_static` (the SWIG wrapper plus `rr_lua_core`), for hosts
  that cannot load C modules. Register its entry point before scripts run:

```c++
#include "rrlua/module.hpp"   // extern "C" int luaopen_robotraconteur(lua_State* L);

lua_State* L = luaL_newstate();
luaL_openlibs(L);
lua_getglobal(L, "package");
lua_getfield(L, -1, "preload");
lua_pushcfunction(L, luaopen_robotraconteur);
lua_setfield(L, -2, "robotraconteur");
lua_pop(L, 2);
// scripts can now require("robotraconteur")
```

Symbols are hidden, so a host can ship its own Boost. Load the module once, on one thread, before
any concurrent loads in other states: SWIG initializes its type table without locking. The module
is linked with `-z nodelete`, so it stays mapped after its last state closes.

## Lending a node to Lua

A host with its own RR node, made with `RR_MAKE_SHARED<RobotRaconteurNode>()` and `Init()`
(never RR's singleton), can lend it to one or more states:

```c++
#include "rrlua/module.hpp"

// after the module is open in L, from host C++ code (it can raise a Lua error):
rl::push_borrowed_node(L, node);
lua_setglobal(L, "hostnode");
```

A borrowed node:

- reports `isOwned() == false`, and cannot be shut down from Lua;
- has its transports started by the host: `startTcpServer` raises;
- keeps running when the state closes; only the services that state registered on it are closed.

Lua services registered on a borrowed node work as on an owned one. To *connect* from a borrowed
node, the host must also install the binding's dynamic stub factory
(`node->SetDynamicServiceFactory(RR_MAKE_SHARED<rl::DynamicStubFactory>())`, from
`rrlua/client.hpp`), which the binding sets only on nodes it creates.

## Reentrancy

A handler or listener that makes a blocking call waits inside the step or wait that ran it. Waits
nest at most 8 deep, and `rr.step` cannot be called from inside a task it is running; both raise
an error rather than deadlock.
