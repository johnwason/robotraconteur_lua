// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
// Helpers shared by the lua_eigen sources. Not installed.
#pragma once

#include "lua_eigen/matrix.hpp"

#include <cmath>
#include <cstdint>
#include <new>

namespace le
{
namespace detail
{

#if LUA_VERSION_NUM >= 502
inline size_t raw_len(lua_State* L, int idx) { return lua_rawlen(L, idx); }
#else
inline size_t raw_len(lua_State* L, int idx) { return lua_objlen(L, idx); }
#endif

inline int abs_index(lua_State* L, int idx)
{
    return (idx > 0 || idx <= LUA_REGISTRYINDEX) ? idx : lua_gettop(L) + idx + 1;
}

// Run an Eigen computation that makes no Lua calls; turn bad_alloc into a Lua error.
template <typename F>
void le_compute(lua_State* L, F&& f)
{
    bool oom = false;
    try
    {
        f();
    }
    catch (const std::bad_alloc&)
    {
        oom = true;
    }
    if (oom)
        luaL_error(L, "lua_eigen: out of memory");
}

inline std::int64_t check_dim(lua_State* L, int idx, const char* what)
{
    lua_Number n = luaL_checknumber(L, idx);
    if (!(n >= 0) || n != std::floor(n) || n > static_cast<lua_Number>(1LL << 40))
        luaL_argerror(L, idx, lua_pushfstring(L, "%s must be a non-negative integer", what));
    return static_cast<std::int64_t>(n);
}

// 1-based index in [1, n]; returns the 0-based index.
inline std::int64_t check_index(lua_State* L, int idx, std::int64_t n, const char* what)
{
    lua_Number v = luaL_checknumber(L, idx);
    if (v != std::floor(v) || v < 1 || v > static_cast<lua_Number>(n))
        luaL_argerror(L, idx,
                      lua_pushfstring(L, "%s index %f out of range 1..%d", what, (double)v, (int)n));
    return static_cast<std::int64_t>(v) - 1;
}

inline bool is_vector(const MatrixHeader* m) { return m->rows == 1 || m->cols == 1; }

inline void require_same_size(lua_State* L, const MatrixHeader* a, const MatrixHeader* b, const char* op)
{
    if (a->rows != b->rows || a->cols != b->cols)
        luaL_error(L, "lua_eigen: %s: dimension mismatch (%dx%d and %dx%d)", op, (int)a->rows,
                   (int)a->cols, (int)b->rows, (int)b->cols);
}

inline void set_funcs(lua_State* L, const luaL_Reg* regs)
{
    for (; regs->name; ++regs)
    {
        lua_pushcfunction(L, regs->func);
        lua_setfield(L, -2, regs->name);
    }
}

// set_funcs into the table at absolute index idx (no-op when idx is 0).
inline void set_funcs_at(lua_State* L, int idx, const luaL_Reg* regs)
{
    if (idx == 0)
        return;
    for (; regs->name; ++regs)
    {
        lua_pushcfunction(L, regs->func);
        lua_setfield(L, idx, regs->name);
    }
}

// Register functions defined in other source files: methods into the table at
// methods_idx, module functions into the table at module_idx (an index of 0 skips it).
void register_linalg(lua_State* L, int methods_idx, int module_idx);
void register_spatial(lua_State* L, int methods_idx, int module_idx);

} // namespace detail
} // namespace le
