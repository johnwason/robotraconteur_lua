-- M1.3: rotations, transforms, quaternions [w, x, y, z], RPY (R = Rz(y) Ry(p) Rx(r)) and
-- axis-angle, against known values.
local t = require("testutil")
local la = require("lua_eigen")

io.write("runtime: ", jit and jit.version or _VERSION, "\n")

local TOL = 1e-12
local pi = math.pi

local function near(a, b, what, tol)
  if math.abs(a - b) > (tol or TOL) then
    error((what or "value") .. ": expected " .. b .. ", got " .. a, 2)
  end
end

local function closem(a, b, what, tol)
  t.eq(a:rows(), b:rows(), (what or "") .. " rows"); t.eq(a:cols(), b:cols(), (what or "") .. " cols")
  local d = (a - b):norm()
  if d > (tol or 1e-10) then error((what or "matrices") .. " differ by " .. d, 2) end
end

local M, V = la.matrix, la.vector

t.check("elementary rotations", function()
  closem(la.rotZ(pi / 2), M { { 0, -1, 0 }, { 1, 0, 0 }, { 0, 0, 1 } }, "rotZ")
  closem(la.rotX(pi / 2), M { { 1, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 } }, "rotX")
  closem(la.rotY(pi / 2), M { { 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 } }, "rotY")
  closem(la.rotZ(pi / 2) * V { 1, 0, 0 }, V { 0, 1, 0 }, "rotates x to y")
end)

t.check("axis-angle", function()
  closem(la.axisAngle(V { 0, 0, 2 }, pi / 2), la.rotZ(pi / 2), "axis is normalized")
  local k, a = la.toAxisAngle(la.rotZ(0.3))
  closem(k, V { 0, 0, 1 }); near(a, 0.3)
  k, a = la.toAxisAngle(la.rotX(-0.4))
  closem(k, V { -1, 0, 0 }); near(a, 0.4, "angle in [0, pi]")
  local axis = V { 1, 2, 3 } / V { 1, 2, 3 }:norm()
  k, a = la.toAxisAngle(la.axisAngle(axis, 1.2))
  closem(k, axis, "round trip axis"); near(a, 1.2, "round trip angle")
  k, a = la.toAxisAngle(la.identity(3)); near(a, 0)
  t.raises(function() return la.axisAngle(V { 0, 0, 0 }, 1) end, "non%-zero")
  t.raises(function() return la.axisAngle(V { 1, 0 }, 1) end, "3%-vector")
end)

t.check("roll-pitch-yaw", function()
  local r, p, y = 0.1, -0.2, 0.3
  local R = la.rpy(r, p, y)
  closem(R, la.rotZ(y) * la.rotY(p) * la.rotX(r), "Rz Ry Rx")
  closem(la.rpy(V { r, p, y }), R, "vector form")
  local r2, p2, y2 = la.toRpy(R)
  near(r2, r); near(p2, p); near(y2, y)
  -- gimbal lock: angles are not unique, but they must reproduce the rotation
  for _, pitch in ipairs { pi / 2, -pi / 2 } do
    local G = la.rpy(0.4, pitch, -0.7)
    local a, b, c = la.toRpy(G)
    near(c, 0, "yaw set to 0 at gimbal lock")
    closem(la.rpy(a, b, c), G, "gimbal lock pitch " .. pitch)
  end
end)

t.check("quaternions [w, x, y, z]", function()
  local s = math.sqrt(0.5)
  closem(la.rotToQuat(la.rotZ(pi / 2)), V { s, 0, 0, s }, "rotZ(pi/2)")
  closem(la.quatToRot(V { s, 0, 0, s }), la.rotZ(pi / 2), "back to R")
  closem(la.quatToRot(V { 2 * s, 0, 0, 2 * s }), la.rotZ(pi / 2), "normalized on input")
  local q = la.rotToQuat(la.rotZ(1.5 * pi))
  t.truthy(q[1] >= 0, "w >= 0")
  closem(q, V { s, 0, 0, -s }, "sign chosen with w >= 0")
  local A, B = la.rpy(0.1, 0.2, 0.3), la.axisAngle(V { 1, -1, 2 }, 0.8)
  closem(la.quatToRot(la.quatMul(la.rotToQuat(A), la.rotToQuat(B))), A * B, "quatMul matches R product")
  local R = la.rpy(-1.0, 0.5, 2.5)
  closem(la.quatToRot(la.rotToQuat(R)), R, "round trip")
  near(la.rotToQuat(R):norm(), 1, "unit norm")
  t.raises(function() return la.quatToRot(V { 0, 0, 0, 0 }) end, "non%-zero")
  t.raises(function() return la.quatToRot(V { 1, 0, 0 }) end, "4%-vector")
end)

t.check("transforms", function()
  local T = la.transform(la.rotZ(pi / 2), V { 1, 2, 3 })
  closem(T, M { { 0, -1, 0, 1 }, { 1, 0, 0, 2 }, { 0, 0, 1, 3 }, { 0, 0, 0, 1 } }, "layout")
  closem(T * V { 1, 0, 0, 1 }, V { 1, 3, 3, 1 }, "applies to a point")
  closem(la.transformInverse(T) * T, la.identity(4), "inverse")
  closem(T * la.transformInverse(T), la.identity(4), "inverse (right)")
  local T2 = la.transform(la.rpy(0.3, -0.1, 0.2), V { -1, 0.5, 4 })
  closem(la.transformInverse(T * T2), la.transformInverse(T2) * la.transformInverse(T), "compose inverse")
  local R, p = la.transformSplit(T)
  closem(R, la.rotZ(pi / 2)); closem(p, V { 1, 2, 3 })
  closem(la.transform(nil, V { 1, 2, 3 }), M { { 1, 0, 0, 1 }, { 0, 1, 0, 2 }, { 0, 0, 1, 3 }, { 0, 0, 0, 1 } }, "nil R")
end)

t.check("invalid inputs raise Lua errors", function()
  t.raises(function() return la.toRpy(la.matrix(3, 3, 1)) end, "not a rotation")
  t.raises(function() return la.rotToQuat(la.identity(3) * 2) end, "not a rotation")
  t.raises(function() return la.toRpy(la.identity(4)) end, "3x3")
  t.raises(function() return la.transform(la.identity(3), V { 1, 2 }) end, "3%-vector")
  local bad = la.identity(4); bad:set(4, 1, 1)
  t.raises(function() return la.transformInverse(bad) end, "last row")
  local bad2 = la.identity(4); bad2:set(1, 1, 2)
  t.raises(function() return la.transformSplit(bad2) end, "rotation part")
  t.raises(function() return la.transformInverse(la.identity(3)) end, "4x4")
end)

t.finish()
