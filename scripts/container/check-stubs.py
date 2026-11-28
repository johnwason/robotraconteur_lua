#!/usr/bin/env python3
"""Check that the LuaLS stubs (module/types/robotraconteur.lua) declare exactly the Lua API that
module/robotraconteur.i and the natives it registers expose. Run by static-checks.sh (so by
verify.sh) and by the docs build. Names starting with "_" are test hooks and are not documented.

The API side is read from:
  - each `class X { ... }` block in the .i file (methods; `%rename(Y) X` gives the Lua name);
  - free functions declared in `namespace rl { ... }` outside a class (module functions);
  - `%native(name)` (module functions);
  - `{"name", fn}` entries in the `rl_<class>_methods[]` tables added in %init;
  - EXTRA_MODULE below: fields set from C++ outside the .i file (rr.null, rr.StopIteration,
    and what rl::open_ops adds), each checked to appear in the C++ source named.
The stub side is every `function Local:name(` / `function rr.name(` and `rr.name =`, where
`---@class robotraconteur.X` is followed by `local Local = {}`. A `---@class` with no `local` after
it (option and handler table shapes) is documentation only and is not checked.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
IFACE = ROOT / "module/robotraconteur.i"
STUB = ROOT / "module/types/robotraconteur.lua"

# Lua-visible names set from C++ outside the SWIG declarations: name -> (source file, pattern).
EXTRA_MODULE = {
    "null": ("module/robotraconteur.i", r'lua_pushliteral\(L, "null"\)'),
    "StopIteration": ("module/robotraconteur.i", r'lua_pushliteral\(L, "StopIteration"\)'),
    "await": ("rr_lua_core/src/ops.cpp", r'lua_pushliteral\(L, "await"\)'),
}
# Classes whose methods are set from C++ rather than SWIG: class -> (file, regex). Each match's
# first group is one method name.
EXTRA_CLASSES = {
    # rr.array userdata: the kMethods luaL_Reg table.
    "Array": ("rr_lua_core/src/array.cpp", r'\{"(\w+)", m_\w+\}'),
    # Async op userdata: fields of its __index table.
    "Op": ("rr_lua_core/src/ops.cpp", r'lua_setfield\(L, -2, "(isDone|result)"\)'),
}

NATIVE_TABLES = {"client": "Client", "node": "Node", "service": "Service"}


def public(name):
    return not name.startswith("_")


def interface_api():
    text = IFACE.read_text()
    renames = {old: new for new, old in re.findall(r"%rename\((\w+)\)\s+(\w+);", text)}
    classes = {}
    module = set()
    # Class bodies.
    for m in re.finditer(r"^class (\w+)\s*\{(.*?)^\};", text, re.S | re.M):
        cname = renames.get(m.group(1), m.group(1))
        methods = set()
        for line in m.group(2).splitlines():
            line = line.strip()
            if not line or line.startswith(("%", "//", "public:", "~")):
                continue
            fm = re.match(r"[\w:<>\s\*&]+?[\s\*&](\w+)\s*\(", line)
            if fm and public(fm.group(1)):
                methods.add(fm.group(1))
        classes[cname] = methods
    # Free functions in namespace rl, outside class bodies.
    ns = re.search(r"^namespace rl\s*\{(.*?)^\}$", text, re.S | re.M).group(1)
    ns = re.sub(r"^class \w+\s*\{.*?^\};", "", ns, flags=re.S | re.M)
    for line in ns.splitlines():
        fm = re.match(r"\s*[\w:<>\*&]+[\s\*&]+(\w+)\s*\(", line)
        if fm and not line.strip().startswith(("%", "//", "class")) and public(fm.group(1)):
            module.add(fm.group(1))
    module |= {n for n in re.findall(r"%native\((\w+)\)", text) if public(n)}
    # Native methods added to classes in %init.
    for key, cname in NATIVE_TABLES.items():
        tm = re.search(r"rl_%s_methods\[\]\s*=\s*\{(.*?)\};" % key, text, re.S)
        if not tm:
            sys.exit(f"check-stubs: native method table rl_{key}_methods not found in {IFACE.name}")
        classes.setdefault(cname, set()).update(re.findall(r'\{"(\w+)"', tm.group(1)))
    for name, (src, pat) in EXTRA_MODULE.items():
        if not re.search(pat, (ROOT / src).read_text()):
            sys.exit(f"check-stubs: {name} is listed as set in {src}, but /{pat}/ is not there")
        module.add(name)
    for cname, (src, pat) in EXTRA_CLASSES.items():
        names = {n for n in re.findall(pat, (ROOT / src).read_text()) if public(n)}
        if not names:
            sys.exit(f"check-stubs: no {cname} methods matching /{pat}/ in {src}")
        classes[cname] = names
    return classes, module


def stub_api():
    text = STUB.read_text()
    local_class = {}
    for m in re.finditer(r"^---\s*@class\s+robotraconteur\.(\w+)[^\n]*\n(?:---[^\n]*\n)*local (\w+)\s*=", text, re.M):
        local_class[m.group(2)] = m.group(1)
    classes = {c: set() for c in local_class.values()}
    module = set()
    for m in re.finditer(r"^function (\w+)([.:])(\w+)\s*\(", text, re.M):
        obj, _, name = m.groups()
        if obj == "rr":
            module.add(name)
        elif obj in local_class:
            classes[local_class[obj]].add(name)
        else:
            sys.exit(f"check-stubs: {STUB.name}: function on unknown table {obj!r}")
    module |= set(re.findall(r"^rr\.(\w+)\s*=", text, re.M))
    return classes, module


def main():
    iclasses, imodule = interface_api()
    sclasses, smodule = stub_api()
    problems = []

    def diff(where, want, have):
        for n in sorted(want - have):
            problems.append(f"{where}: {n} is in the interface but not in the stubs")
        for n in sorted(have - want):
            problems.append(f"{where}: {n} is in the stubs but not in the interface")

    diff("module robotraconteur", imodule, smodule)
    for c in sorted(set(iclasses) | set(sclasses)):
        if c not in sclasses:
            problems.append(f"class {c}: missing from the stubs")
        elif c not in iclasses:
            problems.append(f"class {c}: in the stubs but not in the interface")
        else:
            diff(f"class {c}", iclasses[c], sclasses[c])
    if problems:
        print("\n".join(problems), file=sys.stderr)
        print(f"check-stubs: {len(problems)} difference(s) between {IFACE.relative_to(ROOT)} "
              f"and {STUB.relative_to(ROOT)}", file=sys.stderr)
        return 1
    n = sum(len(v) for v in iclasses.values()) + len(imodule)
    print(f"check-stubs: {len(iclasses)} classes, {n} names match")
    return 0


if __name__ == "__main__":
    sys.exit(main())
