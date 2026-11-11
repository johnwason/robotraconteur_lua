// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
// Entry point of the standalone lua_eigen module. The implementation is in the static
// library, whose symbols the module link hides (--exclude-libs,ALL), so the exported
// luaopen_ function must be defined here.
#include "lua_eigen/matrix.hpp"

extern "C" __attribute__((visibility("default"))) int luaopen_lua_eigen(lua_State* L)
{
    return le::open(L);
}
