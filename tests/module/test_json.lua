-- JSON encoding of values (node:jsonEncode, jsonDecode, jsonEncodeDocument, jsonDecodeDocument),
-- with types from a service definition registered with the node.
local t = require("testutil")
local rr = require("robotraconteur")

local DEF = [[
service experimental.lua_json

stdver 0.10

enum Color
    red = 1,
    green,
    blue = 10
end

namedarray Vec3
    field double x
    field double y
    field double z
end

pod Point
    field double x
    field double y
end

struct Inner
    field string name
    field double[] values
end

struct Outer
    field int32 id
    field Inner inner
    field Inner{list} inners
    field varvalue extra
    field Color color
    field Point p
    field Vec3 v
    field string{int32} names
end

object Obj
    property double p
end
]]
local NS = "experimental.lua_json."

local node = rr.createNode{}
node:registerServiceType(DEF)

-- Encode as a value and as a document, decode both, and check the document's type.
local function rt(value, type)
  local j = node:jsonEncode(value, type)
  local v = node:jsonDecode(j, type)
  local doc = node:jsonEncodeDocument(value, type)
  local v2, type2 = node:jsonDecodeDocument(doc)
  t.eq(type2, type, "document type")
  return j, v, v2
end

t.check("numbers and strings", function()
  t.eq(node:jsonEncode(1.5, "double"), "1.5")
  t.eq(node:jsonDecode("1.5", "double"), 1.5)
  local j, a, a2 = rt(rr.array("int32", { 1, 2, 3 }), "int32[]")
  t.eq(j, "[1,2,3]")
  t.eq(#a, 3); t.eq(a[3], 3); t.eq(a2[1], 1)
  local _, c = rt({ real = 1, imag = -2 }, "cdouble")
  t.eq(c.real, 1); t.eq(c.imag, -2)
  local _, b = rt(true, "bool")
  t.eq(b, true)
  local _, s, s2 = rt("hello \xc3\xa9", "string")
  t.eq(s, "hello \xc3\xa9"); t.eq(s2, "hello \xc3\xa9")
  local _, m = rt(rr.multidim("double", { 2, 3 }), "double[*]")
  local d = m:dims(); t.eq(#d, 2); t.eq(d[1], 2); t.eq(d[2], 3)
end)

t.check("containers", function()
  local _, l = rt({ "a", "b" }, "string{list}")
  t.eq(#l, 2); t.eq(l[2], "b")
  local _, m = rt({ [1] = "a", [5] = "b" }, "string{int32}")
  t.eq(m[5], "b")
  local _, n = rt(nil, "string{list}")
  t.eq(n, nil)
end)

t.check("named types", function()
  local _, e = rt(10, NS .. "Color")
  t.eq(e, 10)
  t.eq(node:jsonEncode("green", NS .. "Color"), "2", "enum name accepted on input")
  local _, v = rt({ x = 1, y = 2, z = 3 }, NS .. "Vec3")
  t.eq(v.z, 3)
  local _, p = rt({ { x = 1, y = 2 }, { x = 3, y = 4 } }, NS .. "Point[]")
  t.eq(#p, 2); t.eq(p[2].y, 4)
  local o = {
    id = 7,
    inner = { name = "in", values = rr.array("double", { 1, 2 }) },
    inners = { { name = "a", values = {} } },
    extra = rr.varvalue("string", "x"),
    color = 10,
    p = { x = 5, y = 6 },
    v = { x = 0, y = 0, z = 1 },
    names = { [2] = "two" },
  }
  local _, o2, o3 = rt(o, NS .. "Outer")
  for _, r in ipairs({ o2, o3 }) do
    t.eq(r.id, 7); t.eq(r.inner.name, "in"); t.eq(r.inner.values[2], 2)
    t.eq(r.inners[1].name, "a"); t.eq(r.extra, "x"); t.eq(r.color, 10)
    t.eq(r.p.y, 6); t.eq(r.v.z, 1); t.eq(r.names[2], "two")
  end
end)

t.check("options", function()
  local d = rr.array("double", { 1, 2, 3 })
  t.truthy(node:jsonEncode(d, "double[]", { useBase64 = true }):find("$b64value", 1, true), "useBase64")
  t.truthy(node:jsonEncode(d, "double[]", { base64ArrayLengthThreshold = 2 }):find("$b64value", 1, true),
    "threshold 2")
  t.truthy(not node:jsonEncode(d, "double[]", { base64ArrayLengthThreshold = 3 }):find("$b64value", 1, true),
    "threshold 3")
  t.truthy(node:jsonEncodeDocument(d, "double[]", { indent = 2 }):find("\n", 1, true), "indent")
  t.truthy(node:jsonEncodeDocument(1, NS .. "Color", { embedServiceDefinitions = true })
    :find("$robotraconteur-robdef", 1, true), "embedServiceDefinitions")
  local b64 = node:jsonEncode(d, "double[]", { useBase64 = true })
  t.eq(node:jsonDecode(b64, "double[]")[3], 3, "base64 decodes")
  t.raises(function() node:jsonEncode(d, "double[]", { indent = 1.5 }) end, "integer")
  t.raises(function() node:jsonEncode(d, "double[]", 5) end, "table")
end)

t.check("errors", function()
  t.raises(function() node:jsonDecode("[1,", "double[]") end, "InvalidArgument")
  t.raises(function() node:jsonDecode('"x"', "double[]") end, "InvalidArgument")
  t.raises(function() node:jsonEncode(1, "experimental.not_registered.S") end)
  t.raises(function() node:jsonEncode(rr.varvalue("double", 1), "varvalue") end, "concrete")
  t.raises(function() node:jsonEncode(1.5, "int32") end)
end)

t.check("client option", function()
  -- Types pulled by a client: the client's node does not register the service type
  local server = rr.createNode { name = "experimental.lua_json_server" }
  server:registerServiceType([[
service experimental.lua_json_pulled

stdver 0.10

struct Pulled
    field string s
    field int32[] a
end

object Root
    property double p
end
]])
  local port = server:startTcpServer(0)
  server:registerService("svc", "experimental.lua_json_pulled.Root", {
    getProperty = function() return 1.5 end,
  })
  local cnode = rr.createNode { name = "experimental.lua_json_client" }
  local c = cnode:connectService("rr+tcp://localhost:" .. port .. "?service=svc")
  local T = "experimental.lua_json_pulled.Pulled"
  local v = { s = "abc", a = rr.array("int32", { 1, 2 }) }

  t.raises(function() cnode:jsonEncode(v, T) end)
  local j = cnode:jsonEncode(v, T, { client = c })
  local v2 = cnode:jsonDecode(j, T, { client = c })
  t.eq(v2.s, "abc"); t.eq(v2.a[2], 2)
  local doc = cnode:jsonEncodeDocument(v, T, { client = c, embedServiceDefinitions = true })
  t.truthy(doc:find("$robotraconteur-robdef", 1, true), "pulled definition embedded")
  local v3, typ = cnode:jsonDecodeDocument(doc, { client = c })
  t.eq(typ, T); t.eq(v3.s, "abc")

  t.raises(function() cnode:jsonEncode(1, "double", { client = rr.array("double", { 1 }) }) end, "client")
  t.raises(function() cnode:jsonEncode(1, "double", { client = cnode }) end, "client")
  t.raises(function() server:jsonEncode(v, T, { client = c }) end, "another node")
  c:close()
  t.raises(function() cnode:jsonEncode(v, T, { client = c }) end, "closed")
  cnode:shutdown()
  server:shutdown()
end)

node:shutdown()
t.raises(function() node:jsonEncode(1, "double") end, "shut down")

t.finish()
