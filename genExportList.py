#!/usr/bin/env python3
import argparse, subprocess, re, sys, pathlib
from dataclasses import dataclass

@dataclass
class Sym:
    addr: str; bind: str; typ: str; sect: str; size: str; name: str

LINE_RE = re.compile(
    r"^(?P<addr>[0-9A-Fa-f]+)\s+(?P<bind>[glu])\s+(?P<type>[Ff])\s+"
    r"(?P<sect>\S+)\s+(?P<size>[0-9A-Fa-f]+)\s+(?P<name>.+?)\s*$"
)

def run_objdump(path: str, demangle: bool) -> list[Sym]:
    args = ["objdump", "-t" + ("C" if demangle else ""), path]
    try:
        out = subprocess.check_output(args, text=True, stderr=subprocess.STDOUT)
    except subprocess.CalledProcessError as e:
        print(f"[!] objdump failed on {path}\n{e.output}", file=sys.stderr)
        return []

    hidden = set()
    for ln in out.splitlines():
        s = ln.strip()
        if s.startswith(".hidden "):
            hidden.add(s.split(None, 1)[1].strip())

    syms = []
    for ln in out.splitlines():
        s = ln.strip()
        if s.startswith(".hidden "):
            continue
        m = LINE_RE.match(s)
        if not m:
            continue
        name = m.group("name").strip()
        if name.startswith(".hidden "):  # inline visibility
            name = name[len(".hidden "):].strip()
            # once stripped, still treat as hidden
            if name:
                continue
        if name in hidden:
            continue

        sect = m.group("sect").lower()
        if sect in ("*und*", "*undefined*", "undef", "*abs*"):
            continue
        syms.append(Sym(
            addr=m.group("addr"), bind=m.group("bind"), typ=m.group("type"),
            sect=m.group("sect"), size=m.group("size"), name=name
        ))
    return syms

NAME_PARAMS_RE = re.compile(r"""^(?P<qname>.+::.+?)\s*\(\s*(?P<params>[^)]*)\s*\)\s*$""")
def norm(p: str) -> str:
    p = p.strip()
    p = p.replace("struct ", "").replace("class ", "").replace("enum ", "")
    p = p.replace("const ", "").replace(" volatile", "")
    p = re.sub(r"\s*\*\s*", "*", p)
    p = re.sub(r"\s+", " ", p).strip()
    return p

def classify_sig(demangled: str):
    m = NAME_PARAMS_RE.match(demangled)
    if not m: return None, None
    qname = m.group("qname").strip()
    params = m.group("params").strip()
    if params == "" or params == "void":
        return "THINK", qname
    parts = [norm(x) for x in params.split(",")] if params else []
    if len(parts) == 1 and parts[0] in ("CBaseEntity*", "CBaseEntity *"):
        return "TOUCH", qname
    if len(parts) == 4:
        a,b,c,d = parts
        if a in ("CBaseEntity*","CBaseEntity *") and b in ("CBaseEntity*","CBaseEntity *") \
           and c == "USE_TYPE" and d == "float":
            return "USE", qname
    return None, None

def sanitize_id(s: str) -> str:
    return re.sub(r'[^A-Za-z0-9_]', '_', s)

HEADER = r"""// Auto-generated. Do not edit.
// Thunks + registrations for HL SDK callbacks (THINK/TOUCH/USE)

#include <cstddef>
#include  "float.h"
#include  "extdll.h"
#include  "util.h"
#include  "cbase.h"


// Declared elsewhere; we only instantiate
template<typename T> struct FuncWrapper;

"""

SPLIT = "\n// ----------------------\n"

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("objects", nargs="+")
    ap.add_argument("--out", required=True)
    ap.add_argument("--include", action="append", default=[])
    args = ap.parse_args()

    entries = []

    for obj in args.objects:
        dem = [s for s in run_objdump(obj, demangle=True)  if s.bind == 'g' and s.typ.upper() == 'F']
        man = [s for s in run_objdump(obj, demangle=False) if s.bind == 'g' and s.typ.upper() == 'F']
        dem_map = {(s.addr, s.bind, s.typ): s for s in dem}
        man_map = {(s.addr, s.bind, s.typ): s for s in man}

        for key, d in dem_map.items():
            m = man_map.get(key)
            if not m: continue
            kind, qname = classify_sig(d.name)
            if not kind or "::" not in qname: continue
            cls, meth = qname.rsplit("::", 1)
            idname = sanitize_id(f"{cls}__{meth}")
            entries.append({
                "kind": kind, "qname": qname, "mangled": m.name,
                "thunk": f"__Thunk_{idname}", "id": idname
            })

    # de-dup
    seen = set(); uniq = []
    for e in entries:
        k = (e["kind"], e["qname"], e["mangled"])
        if k in seen: continue
        seen.add(k); uniq.append(e)
    uniq.sort(key=lambda x: (x["kind"], x["qname"]))

    out = []
    out.append(HEADER)
    for inc in args.include:
        out.append(f"#include {inc}")
    out.append(SPLIT)

    # Thunk declarations
    out.append('extern "C" {')
    for e in uniq:
        if e["kind"] == "THINK":
            out.append(f'  void {e["thunk"]}(void* self) asm("{e["mangled"]}");  // {e["qname"]}()')
        elif e["kind"] == "TOUCH":
            out.append(f'  void {e["thunk"]}(void* self, void* other) asm("{e["mangled"]}");  // {e["qname"]}(CBaseEntity*)')
        else:
            out.append(f'  void {e["thunk"]}(void* self, void* activator, void* caller, int useType, float value) asm("{e["mangled"]}");  // {e["qname"]}(CBaseEntity*,CBaseEntity*,USE_TYPE,float)')
    out.append("}\n")

    # Registrations
    out.append("// Registrations")
    for e in uniq:
        nm = e["qname"].replace('"','\\"')
        if e["kind"] == "THINK":
            out.append(f'__attribute__((used)) static FuncWrapper<BASEPTR> reg_think_{e["id"]}((BASEPTR)&{e["thunk"]}, "{nm}");')
        elif e["kind"] == "TOUCH":
            out.append(f'__attribute__((used)) static FuncWrapper<ENTITYFUNCPTR> reg_touch_{e["id"]}((ENTITYFUNCPTR)&{e["thunk"]}, "{nm}");')
        else:
            out.append(f'__attribute__((used)) static FuncWrapper<USEPTR>   reg_use_{e["id"]}((USEPTR)&{e["thunk"]}, "{nm}");')

    out.append("")
    pathlib.Path(args.out).write_text("\n".join(out))
    print(f"[ok] wrote {args.out} with {len(uniq)} entries")

if __name__ == "__main__":
    main()
