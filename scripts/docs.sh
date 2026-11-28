#!/usr/bin/env bash
# Build the documentation site into build/docs/ inside the project container. Sphinx runs with
# -W, so any warning fails the build. Needs network on the first run, to fetch the pinned
# Python packages and lua-language-server into .deps/; no RR core build is needed.
#
#   scripts/docs.sh          build the site
#   scripts/docs.sh --lock   regenerate docs/requirements.txt from docs/requirements.in
set -euo pipefail
source "$(dirname "$0")/lib/container.sh"

rrlua_ensure_image
if [ "${1:-}" = "--lock" ]; then
  rrlua_run -- bash scripts/container/docs-lock.sh
else
  rrlua_run -- bash scripts/container/docs-steps.sh
fi
