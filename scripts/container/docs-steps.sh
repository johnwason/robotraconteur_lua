#!/usr/bin/env bash
# Runs inside the project container (see scripts/docs.sh).
set -euo pipefail
cd /work
source scripts/docs-pins.sh
DEPS=/work/.deps

# Python venv with the hashed, pinned Sphinx stack. Rebuilt when requirements.txt changes.
venv=$DEPS/docs-venv
req_hash=$(sha256sum docs/requirements.txt | cut -c1-16)
if [ "$(cat "$venv/.req-hash" 2>/dev/null)" != "$req_hash" ]; then
  echo "== docs: python venv"
  rm -rf "$venv"
  python3 -m venv "$venv"
  "$venv/bin/pip" install --no-deps --require-hashes -r docs/requirements.txt
  echo "$req_hash" > "$venv/.req-hash"
fi

# lua-language-server, which sphinx-lua-ls runs to read the stubs.
case "$(uname -m)" in
  x86_64) luals_arch=x64; luals_sha=$LUALS_SHA256_X64 ;;
  aarch64) luals_arch=arm64; luals_sha=$LUALS_SHA256_ARM64 ;;
  *) echo "unsupported architecture $(uname -m)" >&2; exit 1 ;;
esac
luals=$DEPS/lua-language-server-$LUALS_VERSION
if [ ! -x "$luals/bin/lua-language-server" ]; then
  echo "== docs: lua-language-server $LUALS_VERSION"
  tgz=$DEPS/downloads/lua-language-server-$LUALS_VERSION-linux-$luals_arch.tar.gz
  mkdir -p "$DEPS/downloads"
  curl -fL --retry 3 -o "$tgz.part" "$LUALS_URL_BASE/lua-language-server-$LUALS_VERSION-linux-$luals_arch.tar.gz"
  echo "$luals_sha  $tgz.part" | sha256sum -c -
  mv "$tgz.part" "$tgz"
  rm -rf "$luals.part"; mkdir -p "$luals.part"
  tar -xzf "$tgz" -C "$luals.part"
  mv "$luals.part" "$luals"
fi

echo "== docs: stub check"
python3 scripts/container/check-stubs.py

echo "== docs: sphinx-build"
rm -rf build/docs build/docs-doctrees
PATH="$luals/bin:$PATH" "$venv/bin/sphinx-build" -W --keep-going -n -b html \
  -d build/docs-doctrees docs build/docs
echo "== docs: built build/docs/index.html"
