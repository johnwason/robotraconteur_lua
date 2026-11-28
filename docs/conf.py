# Sphinx configuration for the robotraconteur_lua documentation. Build with scripts/docs.sh.
project = "Robot Raconteur for Lua"
author = "the robotraconteur_lua authors"
copyright = "2026, the robotraconteur_lua authors"

extensions = [
    "myst_parser",
    "sphinx_lua_ls",
]

source_suffix = {".rst": "restructuredtext", ".md": "markdown"}
exclude_patterns = ["requirements.*", "_build"]
myst_heading_anchors = 3

primary_domain = "lua"
default_role = "lua:obj"
highlight_language = "lua"

# API reference: sphinx-lua-ls reads the LuaLS stubs in module/types/ through the
# lua-language-server that scripts/docs.sh puts on PATH. Never download one at build time.
lua_ls_backend = "luals"
lua_ls_project_root = ".."
lua_ls_project_directories = ["module/types"]
lua_ls_auto_install = False
lua_ls_lua_version = "5.4"
lua_ls_default_options = {
    "members": "",
    "member-order": "bysource",
}

html_theme = "sphinx_rtd_theme"
html_title = "Robot Raconteur for Lua"
html_theme_options = {"navigation_depth": 3}
html_show_sourcelink = False
