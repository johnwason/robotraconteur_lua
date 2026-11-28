# Lending a host node to Lua

An internal feature for host plugins, beyond what the other Robot Raconteur wrappers offer.
Scripts normally create their own nodes ({lua}`robotraconteur.createNode`); see
[Embedding in a host](embedding.md).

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

