#!/usr/bin/env python3
"""Builds a tiny .wia image from instruction words, for tools/tests/run_tests.sh.

Opcode numbers are read from VM/inc/CommandsTable.h, so the tests follow the instruction set.
Header layout (what tools/host_sim reads): +8 image size, +12 ro_end, +16 ram_need, payload at +32.
usage: make_image.py out.wia  "WORD" "WORD" ...      WORD = OP[:field=value,...] or a hex number, e.g.
       make_image.py out.wia "MOVI:a=0,imm=7" "RWCNTX:kind=4" "JMPI"
Fields: a (bits 23..19, 5-bit register) | kind (bits 23..20) | imm (20/24-bit immediate)
"""
import re, struct, sys, pathlib

root = pathlib.Path(__file__).resolve().parents[2]
ops = {m.group(1): int(m.group(2))
       for m in re.finditer(r'#define\s+([A-Z0-9]+)_\s+(\d+)\b', (root / 'VM/inc/CommandsTable.h').read_text())}

def word(spec):
    if re.fullmatch(r'0x[0-9a-fA-F]+', spec):
        return int(spec, 16)
    name, _, rest = spec.partition(':')
    w = ops[name] << 24
    for item in filter(None, rest.split(',')):
        k, v = item.split('=')
        v = int(v, 0)
        if k == 'a':      w |= (v & 0x1F) << 19
        elif k == 'kind': w |= (v & 0xF) << 20
        elif k == 'imm':  w |= v & 0xFFFFF if name != 'MODE' else v & 0xFFFFFF
        else: raise SystemExit('unknown field ' + k)
    return w

words = [word(s) for s in sys.argv[2:]]
code = b''.join(struct.pack('>I', w) for w in words)
hdr = bytearray(32)
struct.pack_into('<III', hdr, 8, len(code), len(code), 64)
pathlib.Path(sys.argv[1]).write_bytes(bytes(hdr) + code)
