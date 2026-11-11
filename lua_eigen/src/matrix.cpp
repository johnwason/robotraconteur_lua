// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
//
// Matrix userdata (M1.1). Written to the Lua 5.1 C API so it builds for Lua 5.4 and LuaJIT
// without compat-5.3.
//
// Error discipline (CLAUDE.md, "Hard rules"): every argument and dimension check raises its
// Lua error before any Eigen computation starts; output userdata are allocated before
// computing into them; and Eigen computations make no Lua calls. Eigen can only throw
// std::bad_alloc, which le_compute() turns into a Lua error after the C++ scope ends.

#include "lua_eigen/matrix.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <new>

namespace le
{
namespace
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

std::int64_t check_dim(lua_State* L, int idx, const char* what)
{
    lua_Number n = luaL_checknumber(L, idx);
    if (!(n >= 0) || n != std::floor(n) || n > static_cast<lua_Number>(1LL << 40))
        luaL_argerror(L, idx, lua_pushfstring(L, "%s must be a non-negative integer", what));
    return static_cast<std::int64_t>(n);
}

// 1-based index in [1, n]; returns the 0-based index.
std::int64_t check_index(lua_State* L, int idx, std::int64_t n, const char* what)
{
    lua_Number v = luaL_checknumber(L, idx);
    if (v != std::floor(v) || v < 1 || v > static_cast<lua_Number>(n))
        luaL_argerror(L, idx,
                      lua_pushfstring(L, "%s index %f out of range 1..%d", what, (double)v, (int)n));
    return static_cast<std::int64_t>(v) - 1;
}

bool is_vector(const MatrixHeader* m) { return m->rows == 1 || m->cols == 1; }

void require_same_size(lua_State* L, const MatrixHeader* a, const MatrixHeader* b, const char* op)
{
    if (a->rows != b->rows || a->cols != b->cols)
        luaL_error(L, "lua_eigen: %s: dimension mismatch (%dx%d and %dx%d)", op, (int)a->rows,
                   (int)a->cols, (int)b->rows, (int)b->cols);
}

// ---------------------------------------------------------------------------------------
// Construction

// Fill a new matrix from the table at idx: nested rows {{a, b}, {c, d}}, or a flat
// sequence {a, b, c}, which becomes a column vector.
int push_from_table(lua_State* L, int idx)
{
    idx = abs_index(L, idx);
    std::int64_t nrows = static_cast<std::int64_t>(raw_len(L, idx));
    if (nrows == 0)
    {
        push_new(L, 0, 0);
        return 1;
    }
    lua_rawgeti(L, idx, 1);
    bool nested = lua_istable(L, -1);
    lua_pop(L, 1);

    if (!nested)
    {
        MatrixHeader* m = push_new(L, nrows, 1);
        double* d = data(m);
        for (std::int64_t i = 0; i < nrows; ++i)
        {
            lua_rawgeti(L, idx, static_cast<int>(i + 1));
            if (lua_type(L, -1) != LUA_TNUMBER)
                return luaL_error(L, "lua_eigen: element %d is not a number", (int)(i + 1));
            d[i] = lua_tonumber(L, -1);
            lua_pop(L, 1);
        }
        return 1;
    }

    lua_rawgeti(L, idx, 1);
    std::int64_t ncols = static_cast<std::int64_t>(raw_len(L, -1));
    lua_pop(L, 1);
    MatrixHeader* m = push_new(L, nrows, ncols);
    double* d = data(m);
    for (std::int64_t i = 0; i < nrows; ++i)
    {
        lua_rawgeti(L, idx, static_cast<int>(i + 1));
        if (!lua_istable(L, -1))
            return luaL_error(L, "lua_eigen: row %d is not a table", (int)(i + 1));
        if (static_cast<std::int64_t>(raw_len(L, -1)) != ncols)
            return luaL_error(L, "lua_eigen: row %d has %d elements, expected %d", (int)(i + 1),
                              (int)raw_len(L, -1), (int)ncols);
        for (std::int64_t j = 0; j < ncols; ++j)
        {
            lua_rawgeti(L, -1, static_cast<int>(j + 1));
            if (lua_type(L, -1) != LUA_TNUMBER)
                return luaL_error(L, "lua_eigen: element (%d, %d) is not a number", (int)(i + 1),
                                  (int)(j + 1));
            d[j * nrows + i] = lua_tonumber(L, -1);
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    return 1;
}

// la.matrix(rows, cols [, fill]) or la.matrix(table)
int l_matrix(lua_State* L)
{
    if (lua_istable(L, 1))
        return push_from_table(L, 1);
    std::int64_t r = check_dim(L, 1, "rows");
    std::int64_t c = check_dim(L, 2, "cols");
    double fill = luaL_optnumber(L, 3, 0.0);
    MatrixHeader* m = push_new(L, r, c);
    std::fill(data(m), data(m) + numel(m), fill);
    return 1;
}

// la.vector(n [, fill]) or la.vector{...}: a column vector.
int l_vector(lua_State* L)
{
    if (lua_istable(L, 1))
    {
        lua_rawgeti(L, 1, 1);
        bool nested = lua_istable(L, -1);
        lua_pop(L, 1);
        if (nested)
            return luaL_argerror(L, 1, "expected a flat sequence of numbers");
        return push_from_table(L, 1);
    }
    std::int64_t n = check_dim(L, 1, "length");
    double fill = luaL_optnumber(L, 2, 0.0);
    MatrixHeader* m = push_new(L, n, 1);
    std::fill(data(m), data(m) + n, fill);
    return 1;
}

int l_zeros(lua_State* L)
{
    std::int64_t r = check_dim(L, 1, "rows");
    std::int64_t c = lua_isnoneornil(L, 2) ? r : check_dim(L, 2, "cols");
    MatrixHeader* m = push_new(L, r, c);
    std::fill(data(m), data(m) + numel(m), 0.0);
    return 1;
}

int l_ones(lua_State* L)
{
    std::int64_t r = check_dim(L, 1, "rows");
    std::int64_t c = lua_isnoneornil(L, 2) ? r : check_dim(L, 2, "cols");
    MatrixHeader* m = push_new(L, r, c);
    std::fill(data(m), data(m) + numel(m), 1.0);
    return 1;
}

int l_identity(lua_State* L)
{
    std::int64_t r = check_dim(L, 1, "rows");
    std::int64_t c = lua_isnoneornil(L, 2) ? r : check_dim(L, 2, "cols");
    MatrixHeader* m = push_new(L, r, c);
    map(m).setIdentity();
    return 1;
}

int l_ismatrix(lua_State* L)
{
    lua_pushboolean(L, test(L, 1) != nullptr);
    return 1;
}

// ---------------------------------------------------------------------------------------
// Methods

int m_rows(lua_State* L)
{
    lua_pushinteger(L, static_cast<lua_Integer>(check(L, 1)->rows));
    return 1;
}

int m_cols(lua_State* L)
{
    lua_pushinteger(L, static_cast<lua_Integer>(check(L, 1)->cols));
    return 1;
}

int m_size(lua_State* L)
{
    MatrixHeader* m = check(L, 1);
    lua_pushinteger(L, static_cast<lua_Integer>(m->rows));
    lua_pushinteger(L, static_cast<lua_Integer>(m->cols));
    return 2;
}

int m_numel(lua_State* L)
{
    lua_pushinteger(L, static_cast<lua_Integer>(numel(check(L, 1))));
    return 1;
}

// Linear (column-major) offset from m:get(i, j) or, for vectors, m:get(k) arguments.
std::int64_t element_offset(lua_State* L, MatrixHeader* m, int first, int nargs)
{
    if (nargs == 1)
    {
        if (!is_vector(m))
            luaL_error(L, "lua_eigen: single index on a %dx%d matrix; use (row, col)", (int)m->rows,
                       (int)m->cols);
        return check_index(L, first, numel(m), "element");
    }
    std::int64_t i = check_index(L, first, m->rows, "row");
    std::int64_t j = check_index(L, first + 1, m->cols, "column");
    return j * m->rows + i;
}

int m_get(lua_State* L)
{
    MatrixHeader* m = check(L, 1);
    int nargs = lua_gettop(L) - 1;
    if (nargs != 1 && nargs != 2)
        return luaL_error(L, "lua_eigen: get expects (row, col) or (index)");
    lua_pushnumber(L, data(m)[element_offset(L, m, 2, nargs)]);
    return 1;
}

int m_set(lua_State* L)
{
    MatrixHeader* m = check(L, 1);
    int nargs = lua_gettop(L) - 1;
    if (nargs != 2 && nargs != 3)
        return luaL_error(L, "lua_eigen: set expects (row, col, value) or (index, value)");
    std::int64_t off = element_offset(L, m, 2, nargs - 1);
    data(m)[off] = luaL_checknumber(L, nargs + 1);
    return 0;
}

int m_copy(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    MatrixHeader* out = push_new(L, a->rows, a->cols);
    std::memcpy(data(out), data(a), sizeof(double) * static_cast<size_t>(numel(a)));
    return 1;
}

int m_fill(lua_State* L)
{
    MatrixHeader* m = check(L, 1);
    double v = luaL_checknumber(L, 2);
    std::fill(data(m), data(m) + numel(m), v);
    lua_settop(L, 1);
    return 1;
}

// m:toTable(): nested rows; vectors (n x 1 or 1 x n) give a flat sequence.
int m_totable(lua_State* L)
{
    MatrixHeader* m = check(L, 1);
    const double* d = data(m);
    if (m->cols == 1 || m->rows == 1)
    {
        std::int64_t n = numel(m);
        lua_createtable(L, static_cast<int>(n), 0);
        for (std::int64_t k = 0; k < n; ++k)
        {
            lua_pushnumber(L, d[k]);
            lua_rawseti(L, -2, static_cast<int>(k + 1));
        }
        return 1;
    }
    lua_createtable(L, static_cast<int>(m->rows), 0);
    for (std::int64_t i = 0; i < m->rows; ++i)
    {
        lua_createtable(L, static_cast<int>(m->cols), 0);
        for (std::int64_t j = 0; j < m->cols; ++j)
        {
            lua_pushnumber(L, d[j * m->rows + i]);
            lua_rawseti(L, -2, static_cast<int>(j + 1));
        }
        lua_rawseti(L, -2, static_cast<int>(i + 1));
    }
    return 1;
}

// ---------------------------------------------------------------------------------------
// Metamethods

int mm_index(lua_State* L)
{
    MatrixHeader* m = check(L, 1);
    if (lua_type(L, 2) == LUA_TNUMBER)
    {
        if (!is_vector(m))
            return luaL_error(L, "lua_eigen: m[k] is only for vectors; use m:get(row, col)");
        lua_pushnumber(L, data(m)[check_index(L, 2, numel(m), "element")]);
        return 1;
    }
    // Methods live in the metatable's "methods" field (upvalue 1).
    lua_pushvalue(L, 2);
    lua_rawget(L, lua_upvalueindex(1));
    return 1;
}

int mm_newindex(lua_State* L)
{
    MatrixHeader* m = check(L, 1);
    if (lua_type(L, 2) != LUA_TNUMBER)
        return luaL_error(L, "lua_eigen: cannot set a %s key on a matrix", luaL_typename(L, 2));
    if (!is_vector(m))
        return luaL_error(L, "lua_eigen: m[k] = v is only for vectors; use m:set(row, col, v)");
    std::int64_t k = check_index(L, 2, numel(m), "element");
    data(m)[k] = luaL_checknumber(L, 3);
    return 0;
}

int mm_len(lua_State* L)
{
    lua_pushinteger(L, static_cast<lua_Integer>(numel(check(L, 1))));
    return 1;
}

int mm_add(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    MatrixHeader* b = check(L, 2);
    require_same_size(L, a, b, "+");
    MatrixHeader* out = push_new(L, a->rows, a->cols);
    le_compute(L, [&] { map(out) = map(a) + map(b); });
    return 1;
}

int mm_sub(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    MatrixHeader* b = check(L, 2);
    require_same_size(L, a, b, "-");
    MatrixHeader* out = push_new(L, a->rows, a->cols);
    le_compute(L, [&] { map(out) = map(a) - map(b); });
    return 1;
}

int mm_unm(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    MatrixHeader* out = push_new(L, a->rows, a->cols);
    le_compute(L, [&] { map(out) = -map(a); });
    return 1;
}

int mm_mul(lua_State* L)
{
    MatrixHeader* a = test(L, 1);
    MatrixHeader* b = test(L, 2);
    if (a && b)
    {
        if (a->cols != b->rows)
            return luaL_error(L, "lua_eigen: *: dimension mismatch (%dx%d times %dx%d)",
                              (int)a->rows, (int)a->cols, (int)b->rows, (int)b->cols);
        MatrixHeader* out = push_new(L, a->rows, b->cols);
        le_compute(L, [&] { map(out).noalias() = map(a) * map(b); });
        return 1;
    }
    MatrixHeader* m = a ? a : b;
    int sidx = a ? 2 : 1;
    if (!m || lua_type(L, sidx) != LUA_TNUMBER)
        return luaL_error(L, "lua_eigen: *: expected a matrix and a matrix or number");
    double s = lua_tonumber(L, sidx);
    MatrixHeader* out = push_new(L, m->rows, m->cols);
    le_compute(L, [&] { map(out) = map(m) * s; });
    return 1;
}

int mm_div(lua_State* L)
{
    MatrixHeader* a = test(L, 1);
    if (!a || lua_type(L, 2) != LUA_TNUMBER)
        return luaL_error(L, "lua_eigen: /: only matrix / number is defined");
    double s = lua_tonumber(L, 2);
    MatrixHeader* out = push_new(L, a->rows, a->cols);
    le_compute(L, [&] { map(out) = map(a) / s; });
    return 1;
}

int mm_eq(lua_State* L)
{
    MatrixHeader* a = test(L, 1);
    MatrixHeader* b = test(L, 2);
    bool eq = a && b && a->rows == b->rows && a->cols == b->cols &&
              std::equal(data(a), data(a) + numel(a), data(b));
    lua_pushboolean(L, eq);
    return 1;
}

int mm_tostring(lua_State* L)
{
    MatrixHeader* m = check(L, 1);
    luaL_Buffer b;
    luaL_buffinit(L, &b);
    char tmp[64];
    std::snprintf(tmp, sizeof tmp, "matrix %dx%d", (int)m->rows, (int)m->cols);
    luaL_addstring(&b, tmp);
    const double* d = data(m);
    for (std::int64_t i = 0; i < m->rows; ++i)
    {
        luaL_addstring(&b, "\n ");
        for (std::int64_t j = 0; j < m->cols; ++j)
        {
            std::snprintf(tmp, sizeof tmp, " %12.6g", d[j * m->rows + i]);
            luaL_addstring(&b, tmp);
        }
    }
    luaL_pushresult(&b);
    return 1;
}

void set_funcs(lua_State* L, const luaL_Reg* regs)
{
    for (; regs->name; ++regs)
    {
        lua_pushcfunction(L, regs->func);
        lua_setfield(L, -2, regs->name);
    }
}

const luaL_Reg kMethods[] = {
    {"rows", m_rows},   {"cols", m_cols}, {"size", m_size},       {"numel", m_numel},
    {"get", m_get},     {"set", m_set},   {"copy", m_copy},       {"fill", m_fill},
    {"toTable", m_totable}, {nullptr, nullptr}};

const luaL_Reg kMeta[] = {{"__newindex", mm_newindex}, {"__len", mm_len},  {"__add", mm_add},
                          {"__sub", mm_sub},           {"__unm", mm_unm},  {"__mul", mm_mul},
                          {"__div", mm_div},           {"__eq", mm_eq},    {"__tostring", mm_tostring},
                          {nullptr, nullptr}};

const luaL_Reg kModule[] = {{"matrix", l_matrix}, {"vector", l_vector},     {"zeros", l_zeros},
                            {"ones", l_ones},     {"identity", l_identity}, {"ismatrix", l_ismatrix},
                            {nullptr, nullptr}};

} // namespace

// ---------------------------------------------------------------------------------------
// Shared API

MatrixHeader* test(lua_State* L, int idx)
{
    void* p = lua_touserdata(L, idx);
    if (!p || !lua_getmetatable(L, idx))
        return nullptr;
    luaL_getmetatable(L, kMatrixMeta);
    bool same = lua_rawequal(L, -1, -2) != 0;
    lua_pop(L, 2);
    return same ? static_cast<MatrixHeader*>(p) : nullptr;
}

MatrixHeader* check(lua_State* L, int idx)
{
    MatrixHeader* m = test(L, idx);
    if (!m)
        luaL_argerror(L, idx, lua_pushfstring(L, "matrix expected, got %s", luaL_typename(L, idx)));
    return m;
}

MatrixHeader* push_new(lua_State* L, std::int64_t rows, std::int64_t cols)
{
    // At most INT_MAX elements (16 GB): keeps every int cast used for Lua table indices
    // and messages exact.
    const std::int64_t max_elems = std::numeric_limits<int>::max();
    if (rows < 0 || cols < 0 || (cols != 0 && rows > max_elems / cols))
        luaL_error(L, "lua_eigen: matrix dimensions %dx%d too large", (int)rows, (int)cols);
    size_t bytes = sizeof(MatrixHeader) + sizeof(double) * static_cast<size_t>(rows * cols);
    auto* m = static_cast<MatrixHeader*>(lua_newuserdata(L, bytes));
    m->rows = rows;
    m->cols = cols;
    push_metatable(L);
    lua_setmetatable(L, -2);
    return m;
}

void push_metatable(lua_State* L)
{
    if (luaL_newmetatable(L, kMatrixMeta))
    {
        set_funcs(L, kMeta);
        lua_newtable(L);
        set_funcs(L, kMethods);
        lua_pushvalue(L, -1);
        lua_setfield(L, -3, "methods");
        lua_pushcclosure(L, mm_index, 1);
        lua_setfield(L, -2, "__index");
        lua_pushliteral(L, "lua_eigen.matrix");
        lua_setfield(L, -2, "__name");
    }
}

int open(lua_State* L)
{
    push_metatable(L);
    lua_pop(L, 1);
    lua_newtable(L);
    set_funcs(L, kModule);
    return 1;
}

} // namespace le
