// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
//
// Lua headers for C++ code in this project. Written against the Lua 5.1 C API plus
// lua-compat-5.3 (CLAUDE.md, D4), so the same code builds for Lua 5.4 and LuaJIT.
#pragma once

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

#include "compat-5.3.h"
