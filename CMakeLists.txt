cmake_minimum_required(VERSION 3.22)
project(robotraconteur_lua VERSION 0.0.1 LANGUAGES C CXX)

# One build tree per Lua runtime, e.g. build/lua54 and build/luajit. scripts/verify.sh
# configures both. The Lua headers and library come from .deps/ (built by
# scripts/bootstrap.sh), never from the system; see CLAUDE.md.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Hide symbols: hosts may ship their own Boost and their own copy of RR.
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(RRLUA_LUA_FLAVOR "lua54" CACHE STRING "Lua runtime: lua54 or luajit")
set_property(CACHE RRLUA_LUA_FLAVOR PROPERTY STRINGS lua54 luajit)
set(RRLUA_LUA_INCLUDE_DIR "" CACHE PATH "Directory holding lua.h for the chosen runtime")
set(RRLUA_LUA_LIBRARY "" CACHE FILEPATH
    "Lua library to link test executables against (modules do not link Lua)")
set(RRLUA_COMPAT53_DIR "" CACHE PATH "lua-compat-5.3 source checkout")

option(RRLUA_BUILD_TESTS "Build tests" ON)

if(NOT RRLUA_LUA_INCLUDE_DIR OR NOT EXISTS "${RRLUA_LUA_INCLUDE_DIR}/lua.h")
  message(FATAL_ERROR "Set RRLUA_LUA_INCLUDE_DIR to a directory containing lua.h "
                      "(run scripts/bootstrap.sh, then configure through scripts/verify.sh)")
endif()

# Interface target carrying the Lua headers. Modules leave Lua symbols unresolved so
# they bind to whatever Lua the host process already has loaded.
add_library(rrlua_lua_headers INTERFACE)
target_include_directories(rrlua_lua_headers INTERFACE "${RRLUA_LUA_INCLUDE_DIR}")
if(RRLUA_COMPAT53_DIR)
  target_include_directories(rrlua_lua_headers INTERFACE "${RRLUA_COMPAT53_DIR}/c-api")
endif()
target_compile_definitions(rrlua_lua_headers INTERFACE
  $<$<STREQUAL:${RRLUA_LUA_FLAVOR},luajit>:RRLUA_LUAJIT=1>)

# Link options for require-able Lua modules: keep everything but luaopen_* hidden,
# including symbols from static archives (Boost, RR core).
function(rrlua_module_link_options target)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(${target} PRIVATE "LINKER:--exclude-libs,ALL")
  endif()
  set_target_properties(${target} PROPERTIES PREFIX "")
endfunction()

if(RRLUA_BUILD_TESTS)
  enable_testing()
endif()

foreach(subdir lua_eigen rr_lua_core module tests)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${subdir}/CMakeLists.txt")
    add_subdirectory(${subdir})
  endif()
endforeach()
