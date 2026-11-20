-- M4: a Lua service, used over TCP by a Lua client on a second node in the same state. The
-- client's blocking calls run the pump, which runs the service's handlers.
local t = require("testutil")
local rr = require("robotraconteur")

io.write("runtime: ", jit and jit.version or _VERSION, "\n")

local DEF = [[
service experimental.lua_server_test

stdver 0.10

struct Point
    field double x
    field double y
end

object Root
    property double speed
    property string name [readonly]
    property Point pos
    function double add(double a, double b)
    function void fail(string msg)
    function Point midpoint(Point a, Point b)
    event moved(Point p, double t)
    objref Child child
    objref Child{int32} kids
end

object Child
    property int32 id
    function string hello(string who)
end
]]

local server = rr.createNode { name = "experimental.lua_server" }
t.check("register type, start TCP server", function()
  t.eq(server:registerServiceType(DEF), "experimental.lua_server_test")
end)
local port = server:startTcpServer(0)
t.truthy(port > 0, "listening port")

local state = { speed = 1.5, pos = { x = 0, y = 0 } }
local calls = 0
local svc = server:registerService("svc", "experimental.lua_server_test.Root", {
  getProperty = function(name)
    calls = calls + 1
    if name == "name" then return "lua service" end
    return state[name]
  end,
  setProperty = function(name, value)
    if name == "speed" and value < 0 then error("speed must not be negative") end
    state[name] = value
  end,
  callFunction = function(name, ...)
    if name == "add" then local a, b = ...; return a + b end
    if name == "fail" then error((...)) end
    if name == "midpoint" then
      local a, b = ...
      return { x = (a.x + b.x) / 2, y = (a.y + b.y) / 2 }
    end
  end,
})
t.eq(svc:getName(), "svc"); t.eq(svc:getType(), "experimental.lua_server_test.Root")

local function child(id)
  return {
    getProperty = function(name) if name == "id" then return id end end,
    callFunction = function(name, who) if name == "hello" then return "hello " .. who .. " from " .. id end end,
  }
end
svc:addObjRef("child", "Child", child(0))
svc:addObjRef("kids", 7, "Child", child(7))
svc:addObjRef("kids", 9, "experimental.lua_server_test.Child", child(9))

local cnode = rr.createNode { name = "experimental.lua_server_client" }
local c = cnode:connectService("rr+tcp://localhost:" .. port .. "?service=svc")

t.check("properties", function()
  t.eq(c:getType(), "experimental.lua_server_test.Root")
  t.eq(c:getProperty("speed"), 1.5)
  c:setProperty("speed", 2.25)
  t.eq(c:getProperty("speed"), 2.25)
  t.eq(state.speed, 2.25)
  t.eq(c:getProperty("name"), "lua service")
  c:setProperty("pos", { x = 1, y = 2 })
  local p = c:getProperty("pos"); t.eq(p.x, 1); t.eq(p.y, 2)
  local err = t.raises(function() c:setProperty("speed", -1) end, "speed must not be negative")
  t.truthy(err:find("RobotRaconteur.OperationFailed"), err)
end)

t.check("functions", function()
  t.eq(c:callFunction("add", 2, 3.5), 5.5)
  local m = c:callFunction("midpoint", { x = 0, y = 0 }, { x = 2, y = 4 })
  t.eq(m.x, 1); t.eq(m.y, 2)
end)

t.check("handler errors reach the client with the message", function()
  t.raises(function() c:callFunction("fail", "boom") end, "boom")
end)

t.check("events", function()
  local got
  c:addEventListener("moved", function(p, tm) got = { p.x, p.y, tm } end)
  svc:fireEvent("moved", { x = 3, y = 4 }, 0.5)
  for _ = 1, 100 do if got then break end; rr.sleep(0.01) end
  t.truthy(got, "event received"); t.eq(got[1], 3); t.eq(got[2], 4); t.eq(got[3], 0.5)
  t.raises(function() svc:fireEvent("moved", 1) end, "takes 2 arguments")
  t.raises(function() svc:fireEvent("nosuch") end, "not found")
end)

t.check("objrefs from the registry", function()
  local ch = c:getObjRef("child")
  t.eq(ch:getType(), "experimental.lua_server_test.Child")
  t.eq(ch:getProperty("id"), 0)
  t.eq(c:getObjRef("kids", 7):callFunction("hello", "lua"), "hello lua from 7")
  t.eq(c:getObjRef("kids", 9):getProperty("id"), 9)
  t.raises(function() c:getObjRef("kids", 8) end, "not found")
  t.raises(function() svc:addObjRef("kids", "Child", child(1)) end, "is indexed")
end)

t.check("closing the service", function()
  c:close()
  svc:close(); svc:close()
  t.raises(function() cnode:connectService("rr+tcp://localhost:" .. port .. "?service=svc") end)
end)

cnode:shutdown()
server:shutdown()
t.finish()
