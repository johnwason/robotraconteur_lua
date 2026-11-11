-- M1.2: linear algebra against hand-computed values, and dimension errors.
local t = require("testutil")
local la = require("lua_eigen")

io.write("runtime: ", jit and jit.version or _VERSION, "\n")

local TOL = 1e-10

local function near(a, b, what, tol)
  if math.abs(a - b) > (tol or TOL) then
    error((what or "value") .. ": expected " .. b .. ", got " .. a, 2)
  end
end

-- Compare a matrix to nested rows (or a flat list for vectors) within TOL.
local function close(m, rows, what, tol)
  if type(rows[1]) ~= "table" then
    t.eq(m:numel(), #rows, (what or "") .. " numel")
    for k = 1, #rows do near(m:get(k), rows[k], (what or "") .. " [" .. k .. "]", tol) end
    return
  end
  t.eq(m:rows(), #rows, (what or "") .. " rows"); t.eq(m:cols(), #rows[1], (what or "") .. " cols")
  for i = 1, #rows do
    for j = 1, #rows[1] do
      near(m:get(i, j), rows[i][j], (what or "") .. " (" .. i .. "," .. j .. ")", tol)
    end
  end
end

local function closem(a, b, what, tol)
  t.eq(a:rows(), b:rows(), (what or "") .. " rows"); t.eq(a:cols(), b:cols(), (what or "") .. " cols")
  near((a - b):norm(), 0, what, tol)
end

t.check("transpose", function()
  close(la.matrix { { 1, 2, 3 }, { 4, 5, 6 } }:transpose(), { { 1, 4 }, { 2, 5 }, { 3, 6 } })
  local v = la.vector { 1, 2 }:transpose(); t.eq(v:rows(), 1); t.eq(v:cols(), 2)
end)

t.check("dot, cross, norm", function()
  t.eq(la.vector { 1, 2, 3 }:dot(la.vector { 4, 5, 6 }), 32)
  t.eq(la.dot(la.matrix { { 1, 2, 3 } }, la.vector { 4, 5, 6 }), 32, "row . column")
  close(la.vector { 1, 0, 0 }:cross(la.vector { 0, 1, 0 }), { 0, 0, 1 })
  close(la.cross(la.vector { 1, 2, 3 }, la.vector { 4, 5, 6 }), { -3, 6, -3 })
  near(la.vector { 3, 4 }:norm(), 5)
  near(la.matrix { { 1, 2 }, { 3, 4 } }:norm(), math.sqrt(30))
  t.raises(function() return la.vector { 1, 2 }:dot(la.vector { 1, 2, 3 }) end, "length mismatch")
  t.raises(function() return la.matrix(2, 2):dot(la.matrix(2, 2)) end, "expected a vector")
  t.raises(function() return la.vector { 1, 2 }:cross(la.vector { 1, 2 }) end, "3%-vectors")
end)

t.check("determinant", function()
  near(la.matrix { { 1, 2 }, { 3, 4 } }:det(), -2)
  near(la.matrix { { 6, 1, 1 }, { 4, -2, 5 }, { 2, 8, 7 } }:det(), -306, "3x3", 1e-9)
  near(la.matrix { { 1, 2 }, { 2, 4 } }:det(), 0)
  t.eq(la.matrix(0, 0):det(), 1)
  t.raises(function() return la.matrix(2, 3):det() end, "square")
end)

t.check("inverse", function()
  close(la.matrix { { 4, 7 }, { 2, 6 } }:inverse(), { { 0.6, -0.7 }, { -0.2, 0.4 } })
  local a = la.matrix { { 6, 1, 1 }, { 4, -2, 5 }, { 2, 8, 7 } }
  closem(a * a:inverse(), la.identity(3), "A * inv(A)")
  t.raises(function() return la.matrix { { 1, 2 }, { 2, 4 } }:inverse() end, "singular")
  t.raises(function() return la.matrix(2, 3):inverse() end, "square")
end)

t.check("solve: QR (default) and LDLT", function()
  local a = la.matrix { { 3, 1 }, { 1, 2 } }
  local b = la.vector { 9, 8 }
  close(la.solve(a, b), { 2, 3 }, "qr")
  close(la.solve(a, b, "qr"), { 2, 3 }, "qr explicit")
  close(la.solve(a, b, "ldlt"), { 2, 3 }, "ldlt")
  -- several right-hand sides
  close(la.solve(a, la.matrix { { 9, 3 }, { 8, 1 } }), { { 2, 1 }, { 3, 0 } }, "multi rhs")
  -- overdetermined: least squares
  local o = la.matrix { { 1, 0 }, { 0, 1 }, { 1, 1 } }
  close(la.solve(o, la.vector { 1, 2, 3.3 }), { 1.1, 2.1 }, "least squares")
  t.raises(function() return la.solve(la.matrix { { 1, 2 }, { 2, 4 } }, b) end, "rank deficient")
  t.raises(function() return la.solve(la.matrix { { 1, 2 }, { 2, 1 } }, b, "ldlt") end, "semidefinite")
  t.raises(function() return la.solve(a, la.vector { 1, 2, 3 }) end, "rows")
  t.raises(function() return la.solve(o, la.vector { 1, 2, 3 }, "ldlt") end, "square")
  t.raises(function() return la.solve(a, b, "lu") end, "method")
end)

t.check("pseudoinverse", function()
  -- rank 1: A = u v^T with |u|^2 |v|^2 = 25, so pinv(A) = A^T / 25
  close(la.matrix { { 1, 2 }, { 2, 4 } }:pinv(), { { 0.04, 0.08 }, { 0.08, 0.16 } })
  local a = la.matrix { { 1, 2 }, { 3, 4 }, { 5, 6 } }
  local p = a:pinv()
  t.eq(p:rows(), 2); t.eq(p:cols(), 3)
  closem(p * a, la.identity(2), "pinv(A) A = I (full column rank)")
  closem(a * p * a, a, "A pinv(A) A = A")
  closem(p, la.solve(a:transpose() * a, a:transpose()), "normal equations", 1e-9)
  -- an explicit tolerance that drops the smaller singular value gives the rank-1 result
  local q = la.matrix { { 1, 0 }, { 0, 1e-12 } }:pinv(1e-6)
  close(q, { { 1, 0 }, { 0, 0 } })
  t.eq(la.matrix(0, 3):pinv():rows(), 3)
  t.raises(function() return a:pinv(-1) end, "non%-negative")
end)

t.check("SVD", function()
  local u, s, v = la.matrix { { 2, 0 }, { 0, -3 } }:svd()
  close(s, { 3, 2 }, "descending singular values")
  local a = la.matrix { { 1, 2 }, { 3, 4 }, { 5, 6 } }
  u, s, v = a:svd()
  t.eq(u:rows(), 3); t.eq(u:cols(), 2); t.eq(s:numel(), 2); t.eq(v:rows(), 2); t.eq(v:cols(), 2)
  local sd = la.matrix(2, 2); sd:set(1, 1, s[1]); sd:set(2, 2, s[2])
  closem(u * sd * v:transpose(), a, "U S V^T = A", 1e-9)
  closem(u:transpose() * u, la.identity(2), "U orthonormal")
  closem(v:transpose() * v, la.identity(2), "V orthonormal")
  near(s[1] * s[1] + s[2] * s[2], 91, "sum of squares = |A|_F^2", 1e-9)
end)

t.check("symmetric eigendecomposition", function()
  local a = la.matrix { { 2, 1 }, { 1, 2 } }
  local vals, vecs = a:eigSym()
  close(vals, { 1, 3 }, "ascending eigenvalues")
  for k = 1, 2 do
    local x = la.vector { vecs:get(1, k), vecs:get(2, k) }
    closem(a * x, x * vals[k], "A v = lambda v (" .. k .. ")")
  end
  local b = la.matrix { { 4, 1, 0 }, { 1, 3, 1 }, { 0, 1, 2 } }
  local bv, bq = b:eigSym()
  local d = la.matrix(3, 3); for k = 1, 3 do d:set(k, k, bv[k]) end
  closem(bq * d * bq:transpose(), b, "Q D Q^T = B", 1e-9)
  t.raises(function() return la.matrix { { 1, 2 }, { 3, 4 } }:eigSym() end, "not symmetric")
  t.raises(function() return la.matrix(2, 3):eigSym() end, "square")
end)

t.finish()
