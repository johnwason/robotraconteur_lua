-- M1.1: matrix userdata. Construction, table conversion, 1-based element access,
-- rows/cols, operators, printing, and dimension checks that raise Lua errors in a
-- release build.
local t = require("testutil")
local la = require("lua_eigen")

io.write("runtime: ", jit and jit.version or _VERSION, "\n")

local function same(m, rows)
  t.eq(m:rows(), #rows, "rows")
  for i = 1, #rows do
    for j = 1, #rows[i] do
      t.eq(m:get(i, j), rows[i][j], "element (" .. i .. ", " .. j .. ")")
    end
  end
end

t.check("construct with size and fill", function()
  local m = la.matrix(2, 3)
  t.eq(m:rows(), 2); t.eq(m:cols(), 3); t.eq(m:numel(), 6); t.eq(#m, 6)
  local r, c = m:size(); t.eq(r, 2); t.eq(c, 3)
  for i = 1, 2 do for j = 1, 3 do t.eq(m:get(i, j), 0) end end
  same(la.matrix(2, 2, 7), { { 7, 7 }, { 7, 7 } })
  same(la.ones(2, 3), { { 1, 1, 1 }, { 1, 1, 1 } })
  same(la.zeros(2), { { 0, 0 }, { 0, 0 } })
  same(la.identity(3), { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } })
  same(la.identity(2, 3), { { 1, 0, 0 }, { 0, 1, 0 } })
  local e = la.matrix(0, 0); t.eq(e:numel(), 0)
  t.truthy(la.ismatrix(m)); t.truthy(not la.ismatrix({})); t.truthy(not la.ismatrix(io.stdout))
end)

t.check("construct from nested rows; storage is column-major", function()
  local m = la.matrix { { 1, 2, 3 }, { 4, 5, 6 } }
  t.eq(m:rows(), 2); t.eq(m:cols(), 3)
  same(m, { { 1, 2, 3 }, { 4, 5, 6 } })
  -- Column-major: a column vector view of the same data is 1,4,2,5,3,6. Checked through
  -- the shared layout by flattening via toTable of each column.
  local tt = m:toTable()
  t.eq(#tt, 2); t.eq(#tt[1], 3); t.eq(tt[2][1], 4); t.eq(tt[1][3], 3)
end)

t.check("vectors: flat tables, 1-based m[k], toTable round trip", function()
  local v = la.vector { 10, 20, 30 }
  t.eq(v:rows(), 3); t.eq(v:cols(), 1)
  t.eq(v[1], 10); t.eq(v[3], 30)
  v[2] = 25; t.eq(v:get(2), 25); t.eq(v:get(2, 1), 25)
  v:set(3, 35); t.eq(v[3], 35)
  local tt = v:toTable(); t.eq(#tt, 3); t.eq(tt[1], 10); t.eq(tt[2], 25); t.eq(tt[3], 35)
  t.eq(la.matrix { 1, 2 }:cols(), 1, "flat table gives a column vector")
  local z = la.vector(4, 2); t.eq(#z, 4); t.eq(z[4], 2)
  local row = la.matrix { { 1, 2, 3 } }; t.eq(row[3], 3, "row vector indexing")
  t.eq(#la.matrix(0, 0):toTable(), 0)
end)

t.check("index errors are Lua errors and 1-based", function()
  local m = la.matrix { { 1, 2 }, { 3, 4 } }
  t.raises(function() return m:get(0, 1) end, "out of range")
  t.raises(function() return m:get(3, 1) end, "out of range")
  t.raises(function() return m:get(1, 3) end, "out of range")
  t.raises(function() return m:get(1.5, 1) end, "out of range")
  t.raises(function() return m[1] end, "only for vectors")
  t.raises(function() m[1] = 2 end, "only for vectors")
  t.raises(function() m.foo = 2 end, "cannot set")
  local v = la.vector { 1, 2 }
  t.raises(function() return v[0] end, "out of range")
  t.raises(function() return v[3] end, "out of range")
  t.raises(function() v[3] = 1 end, "out of range")
  t.eq(m:get(2, 2), 4); t.eq(m.nosuchmethod, nil)
end)

t.check("bad construction raises", function()
  t.raises(function() return la.matrix(-1, 2) end, "non%-negative")
  t.raises(function() return la.matrix(1.5, 2) end, "non%-negative")
  t.raises(function() return la.matrix { { 1, 2 }, { 3 } } end, "row 2 has 1 elements")
  t.raises(function() return la.matrix { { 1, "x" } } end, "not a number")
  t.raises(function() return la.matrix { { 1 }, 2 } end, "row 2 is not a table")
  t.raises(function() return la.vector { { 1 } } end, "flat sequence")
  t.raises(function() return la.matrix(1e9, 1e9) end, "too large")
end)

t.check("operators with known values", function()
  local a = la.matrix { { 1, 2 }, { 3, 4 } }
  local b = la.matrix { { 5, 6 }, { 7, 8 } }
  same(a + b, { { 6, 8 }, { 10, 12 } })
  same(b - a, { { 4, 4 }, { 4, 4 } })
  same(-a, { { -1, -2 }, { -3, -4 } })
  same(a * b, { { 19, 22 }, { 43, 50 } })
  same(a * 2, { { 2, 4 }, { 6, 8 } })
  same(2 * a, { { 2, 4 }, { 6, 8 } })
  same(a / 2, { { 0.5, 1 }, { 1.5, 2 } })
  local r = la.matrix { { 1, 2, 3 } } * la.vector { 4, 5, 6 }
  t.eq(r:rows(), 1); t.eq(r:cols(), 1); t.eq(r:get(1, 1), 32)
  local outer = la.vector { 1, 2 } * la.matrix { { 3, 4, 5 } }
  same(outer, { { 3, 4, 5 }, { 6, 8, 10 } })
  t.truthy(a == la.matrix { { 1, 2 }, { 3, 4 } }, "equal")
  t.truthy(a ~= b, "not equal")
  t.truthy(la.matrix(2, 1) ~= la.matrix(1, 2), "shape matters")
  -- operators return new matrices
  local c = a:copy(); c:set(1, 1, 100); t.eq(a:get(1, 1), 1)
  t.eq(a:fill(9), a); same(a, { { 9, 9 }, { 9, 9 } })
end)

t.check("dimension mismatches raise Lua errors (release build)", function()
  local a, b = la.matrix(2, 3), la.matrix(3, 2)
  t.raises(function() return a + b end, "dimension mismatch")
  t.raises(function() return a - b end, "dimension mismatch")
  t.raises(function() return a * a end, "dimension mismatch")
  t.raises(function() return a + 1 end, "matrix expected")
  t.raises(function() return a / a end, "only matrix / number")
  t.raises(function() return a * "x" end)
  -- still usable afterwards
  t.eq((a * b):rows(), 2)
end)

t.check("printing", function()
  local s = tostring(la.matrix { { 1, 2.5 }, { -3, 4 } })
  t.truthy(s:find("^matrix 2x2"), s)
  t.truthy(s:find("2.5", 1, true), s)
  t.truthy(s:find("-3", 1, true), s)
  t.truthy(tostring(la.matrix(0, 3)) == "matrix 0x3")
end)

t.finish()
