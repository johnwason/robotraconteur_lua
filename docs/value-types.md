# Value types

Types come from the service definition at run time: the same Lua value is converted according to
the type the member declares. There is no generated code.

| RR type | Lua |
|---|---|
| numeric scalar | number (an integer on Lua 5.3+ for integer types) |
| `int64`, `uint64` | number, or a 1-element array box when Lua cannot hold the value exactly (see below) |
| `bool` | boolean |
| complex scalar (`cdouble`, `csingle`) | `{ real = x, imag = y }`; a plain number is accepted on input |
| numeric array, `multidimarray` | {lua}`robotraconteur.Array`; a table of numbers is accepted on input |
| `string` | string (UTF-8) |
| struct, pod, namedarray | table of fields |
| array of pods or namedarrays | 1-based list of tables; multidimensional ones add a `dims` field, `{ dims = {2, 3}, p1, ..., p6 }`, in column-major order |
| list (`T{list}`) | 1-based table; null entries are {lua}`robotraconteur.null` |
| map (`T{int32}`, `T{string}`) | table, keys unchanged |
| enum | integer; a value name (string) is accepted on input |
| `varvalue` | see below |

## Exact conversions

Conversions into a declared type are exact. For integer types, fractional values, values out of
range and `NaN` raise an error; they are never rounded, wrapped or truncated. `bool` accepts a
boolean, `0` or `1`. Struct tables with a field the struct does not have raise `unknown field`, and
the error names the path to the bad value (`for field "a.b"`).

Lists must be sequences `1..n`. A Lua table cannot hold `nil`, so use {lua}`robotraconteur.null`
for a null entry; it is accepted wherever `nil` is.

## Arrays

Numeric arrays arrive as {lua}`robotraconteur.Array` userdata: typed, 1-based, column-major for
multidimensional arrays, and never converted element by element into tables, so large arrays stay
cheap.

```lua
local a = rr.array("double", { 1, 2, 3 })
local z = rr.array("int32", 100)          -- 100 zeros
local m = rr.multidim("double", { 2, 3 }) -- 2x3 zeros
a[2] = 5
print(#a, a[2], a:type(), m:get(2, 3))
for i = 1, #a do print(a[i]) end          -- use a numeric loop, not ipairs
local t = a:toTable()
local bytes = rr.array("uint8", { 72, 105 }):toBytes() -- "Hi"
```

Element type names are `double single int8 uint8 int16 uint16 int32 uint32 int64 uint64 bool
cdouble csingle`. Complex elements read as `{ real = x, imag = y }`.

## 64-bit integers

Lua 5.4 integers are 64-bit signed; LuaJIT numbers hold integers exactly only up to 2^53. An
`int64` or `uint64` value Lua cannot hold exactly comes back as a 1-element array box: every
such value on LuaJIT beyond 2^53, and `uint64` values above `math.maxinteger` on Lua 5.3+.
{lua}`robotraconteur.int64` and {lua}`robotraconteur.uint64` make boxes, from a number or a decimal
string; any 1-element integer array is accepted wherever an integer is.

```lua
c:setProperty("big", rr.uint64("18446744073709551615"))
```

## varvalue

A `varvalue` member can hold any type, so an outgoing value needs its RR type spelled out with
{lua}`robotraconteur.varvalue`, except strings and arrays, which carry their own:

```lua
c:setProperty("anything", "a string")                          -- no tag needed
c:setProperty("anything", rr.array("int32", { 1, 2 }))         -- no tag needed
c:setProperty("anything", rr.varvalue("double", 1.5))
c:setProperty("anything", rr.varvalue("string{list}", { "a", "b" }))
```

Numbers in a received `varvalue` are always arrays: the wire does not distinguish a scalar from a
1-element array.

## JSON

A node encodes any value as JSON, and decodes it back, with the Robot Raconteur JSON Encoding
Standard. The value converts exactly as for a property of the type you give, so the rules above
apply. Spell out the type with named types fully qualified, and register their service
definitions with the node first:

```lua
local node = rr.defaultNode()
node:registerServiceType(robdef_text)

local j = node:jsonEncode(rr.array("double", { 1, 2, 3 }), "double[]")   -- "[1.0,2.0,3.0]"
local a = node:jsonDecode(j, "double[]")                                  -- an rr.array

-- A document states its own type
local doc = node:jsonEncodeDocument(pose, "experimental.my_service.Pose", { indent = 2 })
local value, type = node:jsonDecodeDocument(doc)

-- Types pulled by a client need no registration: pass the client
local c = node:connectService(url)
local js = node:jsonEncode(state, "experimental.my_service.RobotState", { client = c })
local s2 = node:jsonDecode(js, "experimental.my_service.RobotState", { client = c })
```

The root type must be concrete: encode a `varvalue` with the type of its data, not as `"varvalue"`.
`varvalue` fields inside a structure are encoded with their own types. The `client` option, a
client of the same node, adds the service definitions it pulled. Output options are
`indent`, `useBase64`, `base64ArrayLengthThreshold` and `embedServiceDefinitions`
({lua}`robotraconteur.JsonOptions`).
