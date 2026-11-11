# lua_eigen: numerics library, no RR dependency (CLAUDE.md, D11, D12).

find_package(Eigen3 3.4 REQUIRED NO_MODULE)

# Static library for the RR module and host plugins to link in.
add_library(lua_eigen STATIC src/matrix.cpp src/linalg.cpp src/spatial.cpp)
target_include_directories(lua_eigen PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(lua_eigen PUBLIC rrlua_lua_headers Eigen3::Eigen)

# Standalone require-able module: require("lua_eigen").
rrlua_add_module(lua_eigen_module src/module.cpp)
set_target_properties(lua_eigen_module PROPERTIES OUTPUT_NAME lua_eigen)
target_link_libraries(lua_eigen_module PRIVATE lua_eigen)
