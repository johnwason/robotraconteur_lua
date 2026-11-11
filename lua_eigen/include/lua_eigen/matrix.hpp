// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
//
// lua_eigen: a dynamic double matrix stored inline in a Lua userdata and accessed through
// Eigen::Map (CLAUDE.md, D11). Independent of Robot Raconteur (D12). Other modules (the RR
// binding) share the representation through this header: the userdata layout and the
// registry metatable name are the contract.
#pragma once

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

#include <Eigen/Core>

#include <cstdint>

namespace le
{

// Userdata layout: header followed by rows*cols doubles, column-major (as RR multidimarray).
struct MatrixHeader
{
    std::int64_t rows;
    std::int64_t cols;
};

constexpr const char* kMatrixMeta = "lua_eigen.matrix";

inline double* data(MatrixHeader* m) { return reinterpret_cast<double*>(m + 1); }
inline const double* data(const MatrixHeader* m) { return reinterpret_cast<const double*>(m + 1); }
inline std::int64_t numel(const MatrixHeader* m) { return m->rows * m->cols; }

using Map = Eigen::Map<Eigen::MatrixXd>;
inline Map map(MatrixHeader* m)
{
    return Map(data(m), static_cast<Eigen::Index>(m->rows), static_cast<Eigen::Index>(m->cols));
}

// The matrix at idx, or nullptr if that value is not one.
MatrixHeader* test(lua_State* L, int idx);
// The matrix at idx; raises a Lua argument error otherwise.
MatrixHeader* check(lua_State* L, int idx);
// Push a new matrix with uninitialized elements. Raises a Lua error on bad dimensions or
// allocation failure; call it before any non-trivial C++ object is live.
MatrixHeader* push_new(lua_State* L, std::int64_t rows, std::int64_t cols);

// Register the metatable (idempotent) and leave it on the stack.
void push_metatable(lua_State* L);

// Push the module table (what require("lua_eigen") returns). Host plugins that link the
// static library call this, or register it in package.preload.
int open(lua_State* L);

} // namespace le
