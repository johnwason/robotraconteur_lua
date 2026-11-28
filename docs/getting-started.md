# Getting started

## Building

You need Linux x86_64 and [podman](https://podman.io/). Everything third-party (Lua, LuaJIT, RR
core, the Python test peer) is downloaded at pinned versions and built inside the project's
container, so nothing is installed on the host.

```sh
git clone https://github.com/johnwason/robotraconteur_lua
cd robotraconteur_lua
scripts/bootstrap.sh   # container image, Lua 5.4, LuaJIT, RR core (pinned in scripts/pins.sh)
scripts/verify.sh      # builds the module for both runtimes and runs the tests
```

The module is built for each runtime:

| Runtime | Module |
|---|---|
| Lua 5.4 | `build/lua54/lua_modules/robotraconteur.so` |
| LuaJIT 2.1 | `build/luajit/lua_modules/robotraconteur.so` |

The module links RR core statically. It needs the system's Boost (`filesystem`, `chrono`, `thread`,
`random`) and OpenSSL 3 shared libraries, the ones in the container's Ubuntu 24.04 image. A host
that cannot load C modules can link the static library `robotraconteur_lua_static` instead; see
[Embedding in a host](embedding.md).

## Loading the module

Point `LUA_CPATH` at the module directory and `require` it:

```sh
export LUA_CPATH="$PWD/build/lua54/lua_modules/?.so;;"
.deps/lua54/bin/lua -e 'local rr = require("robotraconteur"); print(rr.defaultNode():getNodeName())'
```

The Lua interpreters built by `bootstrap.sh` are `.deps/lua54/bin/lua` and
`.deps/luajit/bin/luajit`. Run them inside the container (`scripts/lib/container.sh` has the
helpers) unless you trust them on your host.

## A first client

```lua
local rr = require("robotraconteur")

-- Connects with this state's default node. Blocks the calling thread until connected.
local c = rr.connectService("rr+tcp://localhost:29200?service=reynard")

print(c:getType())                     -- the service's root object type
c:callFunction("say", "Hello from Lua")
local state = c:peekWireInValue("state")  -- a struct, as a table of fields
print(state.robot_position[1], state.robot_position[2])

c:close()
```

Each call names the member it uses. Argument and return types come from the service definition the
client receives when it connects, so the same Lua table can become a struct, a map or a list,
depending on what the member declares. See [Value types](value-types.md).

## Nodes

Every connection, service and subscription belongs to a *node*, an RR endpoint with its own
identity, transports and registered types. Module-level functions such as
{lua}`robotraconteur.connectService` use a private default node, which the module creates for each
`lua_State` the first time it is needed. Create nodes explicitly when you need a name, a server, or
more than one:

```lua
local node = rr.createNode{ name = "experimental.my_client" }
local c = node:connectService("rr+tcp://localhost:29200?service=reynard")
-- ...
node:shutdown()
```

The default node is never RR's process-wide singleton, so a host's own C++ RR code is unaffected.

## Waiting and stepping

Lua is not thread-safe, so RR's threads never call into Lua. They queue events, callbacks, service
requests and async completions, and the queue is drained only on the Lua thread:

- {lua}`robotraconteur.step` runs queued work for a time budget and returns. A host calls it once
  per frame.
- {lua}`robotraconteur.sleep` waits for a time while still running queued work. Use it in plain
  scripts.
- Blocking calls such as {lua}`robotraconteur.Client.getProperty` also run queued work while they
  wait for their reply, so listeners can fire during a call.

See [Async calls and the pump](async.md).

## Examples

[`examples/`](https://github.com/johnwason/robotraconteur_lua/tree/dev/examples) has Lua ports of
RR core's Python client examples (Reynard the Robot, a standard robot driver, a standard camera).
The test suite runs each of them against stand-in services.
