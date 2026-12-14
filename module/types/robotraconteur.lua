---@meta robotraconteur
-- LuaLS type stubs for require("robotraconteur"), the source of the API reference
-- (docs/api.rst) and of editor completion. scripts/container/check-stubs.py fails verify.sh if
-- these and module/robotraconteur.i disagree on any name. Comments are reStructuredText.

--- Robot Raconteur client and service binding.
---
--- .. code-block:: lua
---
---    local rr = require("robotraconteur")
---
--- **Errors** are raised as strings, prefixed with the calling script's location. Robot
--- Raconteur errors keep their RR name: ``"script.lua:12: RobotRaconteur.InvalidArgument: ..."``.
---
--- **Blocking calls** (marked *Blocks*) are an asynchronous RR request plus a wait that keeps
--- running this ``lua_State``'s queued work (events, callbacks, async completions, and requests
--- to services in this state) until the reply arrives or the node's request timeout passes. An
--- error raised by queued work during the wait propagates out of the blocking call. Waits nest
--- at most 8 deep.
---
--- !doctype module
--- @class robotraconteur
local rr = {}

-- ---------------------------------------------------------------------------------------------
-- Module functions
-- ---------------------------------------------------------------------------------------------

--- Create a node owned by this ``lua_State``.
---
--- The node has a TCP client transport (with discovery listening), a local transport and an
--- intra-process transport. It serves nothing until :lua:meth:`Node.startTcpServer`. It is shut
--- down by :lua:meth:`Node.shutdown` or when the state closes.
---
--- @param opts? robotraconteur.NodeOptions node options; unknown keys raise an error
--- @return robotraconteur.Node node the new node
function rr.createNode(opts) end

--- This state's default node, created the first time it is needed (and again if it was shut
--- down). Module-level shorthands such as :lua:func:`connectService` use it. It is private to the
--- state, never RR's process-wide singleton.
---
--- @return robotraconteur.Node node the default node
function rr.defaultNode() end

--- Connect to a service with the default node: ``rr.defaultNode():connectService(url, options)``.
--- *Blocks.*
---
--- @param url string service URL, for example ``"rr+tcp://localhost:2355?service=robot"``
--- @param options? robotraconteur.ConnectOptions credentials
--- @return robotraconteur.Client client the service's root object
function rr.connectService(url, options) end

--- Run queued work: events, callbacks, async completions, and requests to services in this
--- state. Never waits for work to arrive. A host calls it once per frame.
---
--- With no budget, runs the tasks that were queued when it was called. With a budget, runs
--- tasks until the queue is empty or the budget has passed; the budget is checked after each
--- task, so a budget of 0 still runs one.
---
--- Raises the first error a task raised, leaving later tasks queued. Raises if called from
--- inside a task it is running.
---
--- @param budget? number time budget in seconds, ``>= 0``
--- @return integer count the number of tasks run
function rr.step(budget) end

--- Wait for a time while running queued work, like :lua:func:`step` in a loop.
---
--- @param seconds number time to wait, ``>= 0``
function rr.sleep(seconds) end

--- A monotonic clock, for measuring intervals.
---
--- @return number seconds seconds since an arbitrary start
function rr.time() end

--- Wait for an async operation and return its value, or raise its error.
---
--- Inside a coroutine, it yields until the operation completes; the pump resumes the coroutine
--- with no values. (The first yield returns to whoever resumed the coroutine, which matters
--- for hosts that run their own coroutine schedulers.) Outside a coroutine, it blocks and runs
--- queued work until the operation completes.
---
--- @param op robotraconteur.Op an operation from an ``async*`` call
--- @return any value the operation's value (``nil`` for a void call)
function rr.await(op) end

--- The MD5 hash that RR password files use, for :lua:obj:`ServiceOptions.users`.
---
--- @param password string the password
--- @return string hash 32 hexadecimal characters
function rr.passwordHash(password) end

--- Create a numeric array.
---
--- ``rr.array(type, n[, fill])`` makes ``n`` elements (default zero); ``rr.array(type, values)``
--- converts a table or another array, element by element. Integer element types reject
--- fractional and out-of-range values.
---
--- @param type robotraconteur.ArrayType element type
--- @param n_or_values integer|number[]|robotraconteur.Array element count, or the values
--- @param fill? number|boolean value for every element, when a count is given
--- @return robotraconteur.Array array the new array
function rr.array(type, n_or_values, fill) end

--- Create a multidimensional array (RR ``multidimarray``).
---
--- @param type robotraconteur.ArrayType element type
--- @param dims integer[] dimensions, 1 to 16 of them
--- @param values? number[]|robotraconteur.Array elements in column-major order (default zeros)
--- @return robotraconteur.Array array the new array
function rr.multidim(type, dims, values) end

--- Whether a value is an :lua:class:`Array`.
---
--- @param v any value to test
--- @return boolean isarray
function rr.isarray(v) end

--- Box a 64-bit signed integer as a 1-element ``int64`` array. Use it for values Lua cannot hold
--- exactly (beyond 2^53 on LuaJIT). Any 1-element integer array is accepted wherever an integer
--- is.
---
--- @param x number|string|robotraconteur.Array a number, a decimal string, or a box
--- @return robotraconteur.Array box
function rr.int64(x) end

--- Box a 64-bit unsigned integer as a 1-element ``uint64`` array, as :lua:func:`int64` does.
---
--- @param x number|string|robotraconteur.Array a number, a decimal string, or a box
--- @return robotraconteur.Array box
function rr.uint64(x) end

--- Tag a value with an RR type, for a ``varvalue`` member. Strings and arrays carry their own
--- type and need no tag; other values do.
---
--- .. code-block:: lua
---
---    c:setProperty("v", rr.varvalue("int32[]", {1, 2, 3}))
---    c:setProperty("v", rr.varvalue("string{list}", {"a", "b"}))
---
--- @param type string RR type, for example ``"double"``, ``"int32[]"``, ``"string{list}"``
--- @param value any the value
--- @return robotraconteur.VarValue tagged ``{type = type, value = value}``
function rr.varvalue(type, value) end

--- Sentinel for a null entry in a list or map, since a Lua table cannot hold ``nil``. Accepted
--- wherever ``nil`` is.
---
--- @type userdata
rr.null = nil

--- Raise it from a service's generator to end the iteration: ``error(rr.StopIteration)``.
---
--- @type table
rr.StopIteration = nil

-- ---------------------------------------------------------------------------------------------
-- Table shapes (documentation and type checking only)
-- ---------------------------------------------------------------------------------------------

--- Options for :lua:func:`createNode`.
---
--- @class robotraconteur.NodeOptions
--- @field name? string node name, for example ``"experimental.robot_client"``
--- @field threads? integer thread pool size, 1 to 1000

--- Options for :lua:meth:`Node.jsonEncode`, :lua:meth:`Node.jsonDecode`,
--- :lua:meth:`Node.jsonEncodeDocument` and :lua:meth:`Node.jsonDecodeDocument`. The output options
--- are ignored when decoding. Unknown keys are ignored.
---
--- @class robotraconteur.JsonOptions
--- @field client? robotraconteur.Client a client of this node: named types are also found in the service definitions it pulled
--- @field indent? integer -1 (default) for one line; 0 or more for one element per line, indented by that many spaces
--- @field useBase64? boolean write numeric arrays as ``$b64value``
--- @field base64ArrayLengthThreshold? integer write arrays with more elements than this as ``$b64value``; -1 (default) disables
--- @field embedServiceDefinitions? boolean write ``$robotraconteur-robdef`` with the service definitions a document uses

--- Options for :lua:meth:`Node.connectService`. Unknown keys are ignored.
---
--- @class robotraconteur.ConnectOptions
--- @field username? string user name, for services that require authentication
--- @field credentials? table<string, string|number> credentials, for example ``{password = "..."}``

--- Handlers that serve a Lua object (:lua:meth:`Node.registerService`,
--- :lua:meth:`Service.addObjRef`). Called without ``self``, on the Lua thread, when
--- :lua:func:`step` or a waiting call runs the request. They are looked up on every request, so
--- they can be replaced at run time. A missing handler gives the client ``MemberNotFound``; a
--- Lua error gives it ``OperationFailed`` with the error text.
---
--- For a generator function, ``callFunction`` returns either a *next* function, called as
--- ``next([param])`` for each ``Next``, or a table ``{next = ..., close = ..., abort = ...}``
--- whose functions are called with the table as ``self``. ``error(rr.StopIteration)`` ends it.
---
--- @class robotraconteur.ServiceHandlers
--- @field getProperty? fun(name: string): any return a property's value
--- @field setProperty? fun(name: string, value: any) set a property
--- @field callFunction? fun(name: string, ...: any): any call a function; return its value

--- Options for :lua:meth:`Node.registerService`. Unknown keys are ignored.
---
--- @class robotraconteur.ServiceOptions
--- @field users? string password file text: one ``"name md5hash privileges"`` line per user (see :lua:func:`passwordHash`); turns on authentication
--- @field policies? table<string, string|boolean> security policy entries, merged into the defaults; only used with ``users``
--- @field attributes? table<string, any> service attributes, as for :lua:meth:`Service.setAttributes`

--- One result of :lua:meth:`Node.findServiceByType`.
---
--- @class robotraconteur.ServiceInfo
--- @field name string service name
--- @field nodeName string node name
--- @field nodeID string node ID
--- @field rootObjectType string qualified root object type
--- @field urls string[] connection URLs
--- @field attributes table<string, any> service attributes

--- A value tagged by :lua:func:`varvalue`.
---
--- @class robotraconteur.VarValue
--- @field type string RR type
--- @field value any the value

--- Element type names for :lua:func:`array` and :lua:func:`multidim`.
---
--- @alias robotraconteur.ArrayType "double"|"single"|"int8"|"uint8"|"int16"|"uint16"|"int32"|"uint32"|"int64"|"uint64"|"bool"|"cdouble"|"csingle"

-- ---------------------------------------------------------------------------------------------
-- Node
-- ---------------------------------------------------------------------------------------------

--- A Robot Raconteur node: an endpoint with its own identity, transports and registered types.
--- Every connection, service and subscription belongs to one node. Create one with
--- :lua:func:`createNode`, or use :lua:func:`defaultNode`. A host may also lend a node it owns
--- (*borrowed*); that node cannot be shut down from Lua.
---
--- Methods raise ``"node has been shut down"`` after :lua:meth:`shutdown`.
---
--- @class robotraconteur.Node
local Node = {}

--- @return string name the node name
function Node:getNodeName() end

--- @return string id the node ID
function Node:getNodeID() end

--- Whether this state owns the node (``false`` for a node borrowed from the host).
---
--- @return boolean owned
function Node:isOwned() end

--- @return boolean shutdown whether the node has been shut down
function Node:isShutdown() end

--- Shut the node down, closing its connections and services. Does nothing if already shut
--- down. Raises for a borrowed node.
function Node:shutdown() end

--- Connect to a service. *Blocks.*
---
--- Raises if the service's type was registered on this node with generated code: the Lua client
--- needs it pulled from the service.
---
--- @param url string service URL, for example ``"rr+tcp://localhost:2355?service=robot"``
--- @param options? robotraconteur.ConnectOptions credentials
--- @return robotraconteur.Client client the service's root object
function Node:connectService(url, options) end

--- Connect to a service without blocking.
---
--- @param handler fun(client: robotraconteur.Client?, err: string?)|nil called on completion
--- @param url string service URL
--- @param options? robotraconteur.ConnectOptions credentials
--- @return robotraconteur.Op op its value is the root :lua:class:`Client`
function Node:asyncConnectService(handler, url, options) end

--- Subscribe to a service by URL. The subscription connects, and reconnects after a failure,
--- in the background.
---
--- @param urls string|string[] one URL or a list of URLs
--- @return robotraconteur.Subscription subscription
function Node:subscribeService(urls) end

--- Subscribe to every service of a type that discovery finds.
---
--- @param types string|string[] one qualified root object type or a list of them
--- @return robotraconteur.Subscription subscription
function Node:subscribeServiceByType(types) end

--- Search for services of a type with discovery (``rr+tcp`` only). *Blocks* for the whole
--- timeout.
---
--- @param type string qualified root object type
--- @param timeout? number search time in seconds (default 5)
--- @return robotraconteur.ServiceInfo[] found services; empty if none
function Node:findServiceByType(type, timeout) end

--- Register a service definition with the node, so it can serve objects of its types.
---
--- @param def string the service definition text (``.robdef``)
--- @return string name the definition's name
function Node:registerServiceType(def) end

--- Start serving on TCP, and announce the node to discovery. Raises for a borrowed node: the
--- host starts that node's transports.
---
--- @param port integer port to listen on; 0 picks a free one
--- @return integer port the port listened on
function Node:startTcpServer(port) end

--- Register a service whose root object is served by Lua handlers. Its type's definition must
--- already be registered (:lua:meth:`registerServiceType`).
---
--- @param name string service name
--- @param type string qualified root object type
--- @param handlers robotraconteur.ServiceHandlers handlers for properties and functions
--- @param options? robotraconteur.ServiceOptions authentication and attributes
--- @return robotraconteur.Service service the root object
function Node:registerService(name, type, handlers, options) end

--- Encode a value as JSON, without the document root, for values whose type is known to the
--- reader. The value is converted as for a property of that type (see :doc:`value-types`). Named
--- types must be registered with this node (:lua:meth:`registerServiceType`), or pulled by
--- ``options.client``.
---
--- @param value any the value
--- @param type string the type, with named types fully qualified, for example ``"double[]"`` or ``"experimental.my_service.MyStruct{list}"``
--- @param options? robotraconteur.JsonOptions client and output options
--- @return string json the JSON value
function Node:jsonEncode(value, type, options) end

--- Decode a JSON value of a known type, without the document root.
---
--- @param json string the value in plain form or as an envelope
--- @param type string the type, with named types fully qualified
--- @param options? robotraconteur.JsonOptions the client whose pulled types to use
--- @return any value the value, converted as for a property of that type
function Node:jsonDecode(json, type, options) end

--- Encode a value as a JSON document. The document root states the type, so
--- :lua:meth:`jsonDecodeDocument` does not need it.
---
--- @param value any the value
--- @param type string the type, with named types fully qualified
--- @param options? robotraconteur.JsonOptions client and output options
--- @return string json the JSON document
function Node:jsonEncodeDocument(value, type, options) end

--- Decode a JSON document. Named types must be registered with this node, or pulled by
--- ``options.client``.
---
--- @param json string the JSON document
--- @param options? robotraconteur.JsonOptions the client whose pulled types to use
--- @return any value the value
--- @return string type the type stated by the document
function Node:jsonDecodeDocument(json, options) end

-- ---------------------------------------------------------------------------------------------
-- Client
-- ---------------------------------------------------------------------------------------------

--- A client reference to a service object: the root, from :lua:meth:`Node.connectService`, or a
--- sub-object, from :lua:meth:`getObjRef`. Members are named as strings and checked against the
--- object's type; values convert as in :doc:`value-types`.
---
--- Methods raise ``"client has been closed"`` after the connection is closed.
---
--- @class robotraconteur.Client
local Client = {}

--- Read a property. *Blocks.*
---
--- @param name string property name
--- @return any value
function Client:getProperty(name) end

--- Write a property. *Blocks.*
---
--- @param name string property name
--- @param value any new value
function Client:setProperty(name, value) end

--- Call a function. *Blocks.* The number of arguments must match the definition.
---
--- @param name string function name
--- @param ... any arguments
--- @return any ... the return value; nothing for a void function
function Client:callFunction(name, ...) end

--- Call a generator function. *Blocks* until the generator is created.
---
--- @param name string function name
--- @param ... any arguments, not counting the generator parameter
--- @return robotraconteur.Generator generator
function Client:callGenerator(name, ...) end

--- Read a property without blocking.
---
--- @param handler fun(value: any, err: string?)|nil called on completion
--- @param name string property name
--- @return robotraconteur.Op op
function Client:asyncGetProperty(handler, name) end

--- Write a property without blocking.
---
--- @param handler fun(value: nil, err: string?)|nil called on completion
--- @param name string property name
--- @param value any new value
--- @return robotraconteur.Op op
function Client:asyncSetProperty(handler, name, value) end

--- Call a function without blocking. The handler comes first so the arguments can be varargs.
---
--- @param handler fun(value: any, err: string?)|nil called on completion
--- @param name string function name
--- @param ... any arguments
--- @return robotraconteur.Op op
function Client:asyncCallFunction(handler, name, ...) end

--- Get a sub-object. *Blocks.*
---
--- @param name string objref member name
--- @param index? integer|string index, for an indexed objref
--- @return robotraconteur.Client client the sub-object
function Client:getObjRef(name, index) end

--- @return string type the object's qualified type
function Client:getType() end

--- Whether this is a service's root object, from a connection (``false`` for sub-objects and
--- for clients from a subscription).
---
--- @return boolean root
function Client:isRoot() end

--- The values of an enum.
---
--- @param name string enum name, qualified or relative to this object's service
--- @return table<string, integer> values value names to integers
function Client:getEnum(name) end

--- A new struct, pod or namedarray value with every field at its default.
---
--- @param type string qualified type name
--- @return table value
function Client:newStructure(type) end

--- The constants of a service definition.
---
--- @param service? string definition name (default: this object's)
--- @return table constants
function Client:getConstants(service) end

--- The attributes the service was registered with. Numbers come back as arrays.
---
--- @return table<string, any> attributes
function Client:getServiceAttributes() end

--- Disconnect. Root objects only. Does nothing if already closed. *Blocks.*
function Client:close() end

--- Listen for an event. The listener runs on the Lua thread, during :lua:func:`step` or a
--- waiting call, and gets only events that arrive after it is added. An error it raises is
--- raised by whatever ran it.
---
--- @param name string event name
--- @param fn fun(...: any) called with the event's arguments
--- @return integer id for :lua:meth:`removeEventListener`
function Client:addEventListener(name, fn) end

--- @param id integer from :lua:meth:`addEventListener`
--- @return boolean removed whether a listener was removed
function Client:removeEventListener(id) end

--- Serve a callback member to the service. The function runs on the Lua thread, during
--- :lua:func:`step` or a waiting call; its return value is the reply and its error is sent to
--- the service. If the state does not step within the node's request timeout, the service gets
--- a timeout error.
---
--- @param name string callback name
--- @param fn fun(...: any): any|nil the callback; ``nil`` clears it
function Client:setCallback(name, fn) end

--- Get a memory member. Numeric, ``bool`` and complex memories only.
---
--- @param name string memory name
--- @return robotraconteur.Memory memory
function Client:getMemory(name) end

--- Connect a wire. *Blocks.*
---
--- @param name string wire name
--- @return robotraconteur.WireConnection wire
function Client:connectWire(name) end

--- Connect a pipe endpoint. *Blocks.*
---
--- @param name string pipe name
--- @param index? integer endpoint index (default: any free one)
--- @return robotraconteur.PipeEndpoint endpoint
function Client:connectPipe(name, index) end

--- Read a wire's current in value once, without connecting. *Blocks.*
---
--- @param name string wire name
--- @return any value
function Client:peekWireInValue(name) end

--- Read a wire's current out value once, without connecting. *Blocks.*
---
--- @param name string wire name
--- @return any value
function Client:peekWireOutValue(name) end

--- Set a wire's out value once, without connecting. *Blocks.*
---
--- @param name string wire name
--- @param value any new value
function Client:pokeWireOutValue(name, value) end

-- ---------------------------------------------------------------------------------------------
-- Async operations
-- ---------------------------------------------------------------------------------------------

--- An operation started by an ``async*`` call. When it completes (on the Lua thread, during
--- :lua:func:`step` or a waiting call), its value or error is stored, coroutines in
--- :lua:func:`await` are resumed, and then the handler is called as ``handler(value, err)``.
--- On success ``err`` is ``nil``; on failure ``value`` is ``nil`` and ``err`` is
--- ``"ErrorName: message"``. The operation runs to completion even if the op is discarded.
---
--- @class robotraconteur.Op
local Op = {}

--- @return boolean done whether the operation has completed
function Op:isDone() end

--- The operation's value. Raises the operation's error if it failed, and raises if it is not
--- done yet.
---
--- @return any value
function Op:result() end

-- ---------------------------------------------------------------------------------------------
-- Wires and pipes, client side
-- ---------------------------------------------------------------------------------------------

--- A connected wire (:lua:meth:`Client.connectWire`). Only :lua:meth:`close` blocks; the other
--- methods read or write values the connection holds.
---
--- @class robotraconteur.WireConnection
local WireConnection = {}

--- The latest value from the service. Raises ``ValueNotSet`` if there is none or it expired.
---
--- @return any value
function WireConnection:getInValue() end

--- @return boolean ok whether there is a value
--- @return any value the value, when ``ok``
function WireConnection:tryGetInValue() end

--- The latest value sent. Raises ``ValueNotSet`` if there is none or it expired.
---
--- @return any value
function WireConnection:getOutValue() end

--- @return boolean ok whether there is a value
--- @return any value the value, when ``ok``
function WireConnection:tryGetOutValue() end

--- Send a value to the service.
---
--- @param value any new value
function WireConnection:setOutValue(value) end

--- @return boolean valid whether there is an unexpired in value
function WireConnection:inValueValid() end

--- @return boolean valid whether there is an unexpired out value
function WireConnection:outValueValid() end

--- @return number seconds how long an in value stays valid; -1 means forever
function WireConnection:getInValueLifespan() end

--- @param seconds number how long an in value stays valid; negative means forever
function WireConnection:setInValueLifespan(seconds) end

--- @return number seconds how long an out value stays valid; -1 means forever
function WireConnection:getOutValueLifespan() end

--- @param seconds number how long an out value stays valid; negative means forever
function WireConnection:setOutValueLifespan(seconds) end

--- @return "readonly"|"writeonly"|"both" direction
function WireConnection:direction() end

--- Run a function when a new in value arrives. It runs on the Lua thread; notifications are
--- coalesced, so it sees the latest value, not every value.
---
--- @param fn fun(value: any) called with the latest value
--- @return integer id for :lua:meth:`removeValueChangedListener`
function WireConnection:addValueChangedListener(fn) end

--- @param id integer from :lua:meth:`addValueChangedListener`
--- @return boolean removed whether a listener was removed
function WireConnection:removeValueChangedListener(id) end

--- Close the connection. Does nothing if already closed. *Blocks.*
function WireConnection:close() end

--- A connected pipe endpoint (:lua:meth:`Client.connectPipe`). Received packets queue in the
--- endpoint until read.
---
--- @class robotraconteur.PipeEndpoint
local PipeEndpoint = {}

--- Send a packet. *Blocks* until it is sent.
---
--- @param value any the packet
--- @return number number the packet number
function PipeEndpoint:sendPacket(value) end

--- Take the next received packet. Raises if none is available.
---
--- @return any packet
function PipeEndpoint:receivePacket() end

--- @return boolean ok whether a packet was available
--- @return any packet the packet, when ``ok``
function PipeEndpoint:tryReceivePacket() end

--- The next received packet, left in the queue. Raises if none is available.
---
--- @return any packet
function PipeEndpoint:peekNextPacket() end

--- @return integer count received packets waiting
function PipeEndpoint:available() end

--- @return integer index the endpoint index
function PipeEndpoint:index() end

--- @return boolean unreliable whether the pipe is unreliable (packets may be dropped)
function PipeEndpoint:isUnreliable() end

--- @return "readonly"|"writeonly"|"both" direction
function PipeEndpoint:direction() end

--- @return boolean ack whether sent packets request an acknowledgement
function PipeEndpoint:getRequestPacketAck() end

--- @param ack boolean whether sent packets request an acknowledgement
function PipeEndpoint:setRequestPacketAck(ack) end

--- Run a function when packets arrive. It runs on the Lua thread with no arguments;
--- notifications are coalesced, so read every waiting packet with :lua:meth:`receivePacket`.
---
--- @param fn fun() the listener
--- @return integer id for :lua:meth:`removePacketReceivedListener`
function PipeEndpoint:addPacketReceivedListener(fn) end

--- @param id integer from :lua:meth:`addPacketReceivedListener`
--- @return boolean removed whether a listener was removed
function PipeEndpoint:removePacketReceivedListener(id) end

--- Close the endpoint. Does nothing if already closed. *Blocks.*
function PipeEndpoint:close() end

-- ---------------------------------------------------------------------------------------------
-- Generators and memories
-- ---------------------------------------------------------------------------------------------

--- A generator (:lua:meth:`Client.callGenerator`). Every method *blocks*.
---
--- @class robotraconteur.Generator
local Generator = {}

--- The next value. At the end, raises ``RobotRaconteur.StopIteration``, and does so on every
--- later call.
---
--- @param value? any the parameter, for a generator that takes one
--- @return any value the next value; ``nil`` for a void return type
function Generator:next(value) end

--- Like :lua:meth:`next`, but returns ``false`` at the end instead of raising.
---
--- @param value? any the parameter, for a generator that takes one
--- @return boolean ok ``false`` at the end
--- @return any value the next value, when ``ok``
function Generator:tryNext(value) end

--- Every remaining value. Generators without a parameter only.
---
--- @return any[] values
function Generator:nextAll() end

--- End the generator normally. Does nothing once it has finished.
function Generator:close() end

--- Abort the generator. Does nothing once it has finished.
function Generator:abort() end

--- A memory member: a numeric array or multidimensional array the service holds, read and
--- written in parts. A client memory (:lua:meth:`Client.getMemory`) blocks the Lua thread for
--- each request *without* running queued work. A service memory (:lua:meth:`Service.memory`)
--- is local.
---
--- @class robotraconteur.Memory
local Memory = {}

--- @return string type the element type
function Memory:type() end

--- @return number length the number of elements
function Memory:length() end

--- @return integer[] dims the dimensions
function Memory:dims() end

--- Read elements.
---
--- For an array memory, ``pos`` is a 1-based index and ``count`` defaults to the rest. For a
--- multidimensional memory, both are lists, one entry per dimension.
---
--- @param pos integer|integer[] start
--- @param count? integer|integer[] how many
--- @return robotraconteur.Array data
function Memory:read(pos, count) end

--- Write elements.
---
--- For an array memory, ``pos`` is a 1-based index and ``data`` an array of the memory's type or
--- a table of numbers. For a multidimensional memory, ``pos`` is a list and ``data`` an array.
---
--- @param pos integer|integer[] start
--- @param data robotraconteur.Array|number[] values
function Memory:write(pos, data) end

-- ---------------------------------------------------------------------------------------------
-- Subscriptions
-- ---------------------------------------------------------------------------------------------

--- A service subscription (:lua:meth:`Node.subscribeService`,
--- :lua:meth:`Node.subscribeServiceByType`). It keeps clients connected in the background.
---
--- @class robotraconteur.Subscription
local Subscription = {}

--- @return robotraconteur.Client[] clients the currently connected clients
function Subscription:getConnectedClients() end

--- A connected client. Raises ``ConnectionException`` if none is connected.
---
--- @return robotraconteur.Client client
function Subscription:getDefaultClient() end

--- Wait for a connected client. *Blocks.*
---
--- @param timeout number seconds to wait; negative waits forever
--- @return robotraconteur.Client client
function Subscription:getDefaultClientWait(timeout) end

--- Subscribe to a wire on every connected client.
---
--- @param name string wire name
--- @param servicepath? string path of a sub-object
--- @return robotraconteur.WireSubscription wire
function Subscription:subscribeWire(name, servicepath) end

--- Subscribe to a pipe on every connected client.
---
--- @param name string pipe name
--- @param servicepath? string path of a sub-object
--- @return robotraconteur.PipeSubscription pipe
function Subscription:subscribePipe(name, servicepath) end

--- Close the subscription and its connections.
function Subscription:close() end

--- A wire on every client of a :lua:class:`Subscription`.
---
--- @class robotraconteur.WireSubscription
local WireSubscription = {}

--- The latest value from any client. Raises ``ValueNotSet`` if there is none.
---
--- @return any value
function WireSubscription:getInValue() end

--- @return boolean ok whether there is a value
--- @return any value the value, when ``ok``
function WireSubscription:tryGetInValue() end

--- @return integer count connected wires
function WireSubscription:activeWireConnectionCount() end

--- @param seconds number how long an in value stays valid; negative means forever
function WireSubscription:setInValueLifespan(seconds) end

--- Send a value to every connected wire. Does nothing if none is connected. Raises for a
--- subscription with a service path.
---
--- @param value any new value
function WireSubscription:setOutValueAll(value) end

function WireSubscription:close() end

--- A pipe on every client of a :lua:class:`Subscription`.
---
--- @class robotraconteur.PipeSubscription
local PipeSubscription = {}

--- Take the next packet from any client. Raises if none is available.
---
--- @return any packet
function PipeSubscription:receivePacket() end

--- @return boolean ok whether a packet was available
--- @return any packet the packet, when ``ok``
function PipeSubscription:tryReceivePacket() end

--- @return integer count received packets waiting
function PipeSubscription:available() end

--- @return integer count connected pipe endpoints
function PipeSubscription:activePipeEndpointCount() end

--- Send a packet to every connected endpoint. Does nothing if none is connected. Raises for a
--- subscription with a service path.
---
--- @param value any the packet
function PipeSubscription:sendPacketAll(value) end

function PipeSubscription:close() end

-- ---------------------------------------------------------------------------------------------
-- Services
-- ---------------------------------------------------------------------------------------------

--- A served object: the root, from :lua:meth:`Node.registerService`, or a sub-object, from
--- :lua:meth:`addObjRef`. Properties and functions go to its :lua:class:`ServiceHandlers`;
--- events, wires, pipes and memories are served through the methods here, in native code, so
--- their traffic never waits for Lua.
---
--- @class robotraconteur.Service
local Service = {}

--- @return string name the service name (the root's, for a sub-object)
function Service:getName() end

--- @return string type the object's qualified type
function Service:getType() end

--- Send an event to every connected client. Does not block. The number of arguments must match
--- the definition.
---
--- @param name string event name
--- @param ... any arguments
function Service:fireEvent(name, ...) end

--- Serve a sub-object for an objref member.
---
--- ``svc:addObjRef(name, type, handlers)`` or, for an indexed objref,
--- ``svc:addObjRef(name, index, type, handlers)``.
---
--- @param name string objref member name
--- @param index_or_type integer|string the index (integer or string), or the type when not indexed
--- @param type_or_handlers string|robotraconteur.ServiceHandlers the type (qualified or relative to this service), or the handlers
--- @param handlers? robotraconteur.ServiceHandlers handlers, when an index is given
--- @return robotraconteur.Service child the sub-object
function Service:addObjRef(name, index_or_type, type_or_handlers, handlers) end

--- Serve a wire that sends the latest value to every client.
---
--- @param name string wire name
--- @return robotraconteur.ServiceWire wire
function Service:wireBroadcaster(name) end

--- Serve a wire that keeps the latest value clients send.
---
--- @param name string wire name
--- @return robotraconteur.ServiceWire wire
function Service:wireReceiver(name) end

--- Serve a pipe.
---
--- @param name string pipe name
--- @return robotraconteur.ServicePipe pipe
function Service:pipe(name) end

--- Serve a memory, from a copy of ``initial``.
---
--- @param name string memory name
--- @param initial robotraconteur.Array initial contents, of the memory's element type (and shape, for a multidimensional memory)
--- @return robotraconteur.Memory memory
function Service:memory(name, initial) end

--- Set the service's attributes. Root objects only. Values are strings, arrays, or
--- :lua:func:`varvalue`\ s; plain numbers must be tagged.
---
--- @param attributes table<string, any> attributes
function Service:setAttributes(attributes) end

--- Stop serving. Root objects only. Does nothing if already closed.
function Service:close() end

--- A served wire (:lua:meth:`Service.wireBroadcaster`, :lua:meth:`Service.wireReceiver`).
--- Values are kept even before any client connects.
---
--- @class robotraconteur.ServiceWire
local ServiceWire = {}

--- Set the value sent to every client. Broadcasters only.
---
--- @param value any new value
function ServiceWire:setOutValue(value) end

--- The latest value from a client. Receivers only. Raises ``ValueNotSet`` if there is none.
---
--- @return any value
function ServiceWire:getInValue() end

--- @return boolean ok whether there is a value (always ``false`` for a broadcaster)
--- @return any value the value, when ``ok``
function ServiceWire:tryGetInValue() end

--- @param seconds number how long an in value stays valid; negative means forever
function ServiceWire:setInValueLifespan(seconds) end

--- A served pipe (:lua:meth:`Service.pipe`). Packets from every client endpoint queue together.
---
--- @class robotraconteur.ServicePipe
local ServicePipe = {}

--- Send a packet to every connected endpoint.
---
--- @param value any the packet
--- @return integer count the number of endpoints sent to
function ServicePipe:sendPacket(value) end

--- Take the next packet from any endpoint. Raises if none is available.
---
--- @return any packet
function ServicePipe:receivePacket() end

--- @return boolean ok whether a packet was available
--- @return any packet the packet, when ``ok``
function ServicePipe:tryReceivePacket() end

--- @return integer count received packets waiting
function ServicePipe:available() end

--- @return integer count connected endpoints
function ServicePipe:endpointCount() end

-- ---------------------------------------------------------------------------------------------
-- Arrays
-- ---------------------------------------------------------------------------------------------

--- A typed numeric array, from :lua:func:`array` or :lua:func:`multidim`, or received for a
--- numeric array or ``multidimarray``. Indexing is 1-based and multidimensional arrays are
--- column-major.
---
--- ``a[i]`` reads and ``a[i] = v`` writes element ``i`` (linear index; out of range raises),
--- ``#a`` is the element count, ``==`` compares type, shape and contents, and ``tostring(a)``
--- shows the first 16 elements. Complex elements read as ``{real = x, imag = y}``. Iterate with
--- ``for i = 1, #a``, not ``ipairs``.
---
--- @class robotraconteur.Array
local Array = {}

--- @return robotraconteur.ArrayType type the element type
function Array:type() end

--- @return integer count the number of elements
function Array:numel() end

--- @return integer[] dims the dimensions
function Array:dims() end

--- Read an element: ``a:get(i)`` by linear index, or ``a:get(i1, ..., in)`` by one index per
--- dimension.
---
--- @param ... integer indices
--- @return number|boolean|table value
function Array:get(...) end

--- Write an element: ``a:set(i, v)`` or ``a:set(i1, ..., in, v)``.
---
--- @param ... any indices, then the value
function Array:set(...) end

--- @return any[] values the elements as a flat list, column-major
function Array:toTable() end

--- @return robotraconteur.Array copy a copy
function Array:copy() end

--- A copy with other dimensions and the same element count.
---
--- @param dims integer[] new dimensions
--- @return robotraconteur.Array array
function Array:reshape(dims) end

--- The raw bytes of an ``int8`` or ``uint8`` array, for example an image.
---
--- @return string bytes
function Array:toBytes() end

return rr
