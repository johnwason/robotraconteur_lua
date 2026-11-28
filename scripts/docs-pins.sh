# Pinned documentation tooling. Sourced by scripts/container/docs-steps.sh. Kept out of
# scripts/pins.sh so a docs tool bump does not invalidate the .deps/ cache of the main build.
# The Python packages are pinned, with hashes, in docs/requirements.txt.
# Keep in sync with the "Pinned dependencies" table in CLAUDE.md.

LUALS_VERSION=3.19.2
LUALS_SHA256_X64=93ad326b10f6c00911dd8c450fa098332dbd8f9f45d1052f5636a2d54479b947
LUALS_SHA256_ARM64=17b8e401a874440adeb649e5024c364f2bb9d15156c74a40e56d1ae9a1b2e4f2
LUALS_URL_BASE="https://github.com/LuaLS/lua-language-server/releases/download/${LUALS_VERSION}"
