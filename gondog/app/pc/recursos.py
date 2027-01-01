#!/usr/bin/env python3
"""recursos.py romfs salida.s: mete los archivos de romfs/ dentro del programa."""
import os, sys
R, S = sys.argv[1:3]; v = []
for d, _, fs in os.walk(R):
    for f in sorted(fs):
        p = os.path.join(d, f); n = os.path.relpath(p, R).replace(os.sep, "/")
        if not n.startswith("portadas/"): v.append((n, os.path.abspath(p)))
v.sort(); o = [".section .rodata" if "win" not in sys.argv[3:] else ".section .rdata,\"dr\""]
for i, (n, p) in enumerate(v): o += [".balign 16", "r%d: .incbin \"%s\"" % (i, p), "z%d: .byte 0" % i, "n%d: .asciz \"%s\"" % (i, n)]
o += [".data", ".balign 16", ".globl kRecursos", "kRecursos:"] + [".quad n%d, r%d, z%d" % (i, i, i) for i in range(len(v))] + [".globl kRecursosN", "kRecursosN: .long %d" % len(v)]
if "win" not in sys.argv[3:]: o.append(".section .note.GNU-stack,\"\",%progbits")
open(S, "w").write("\n".join(o) + "\n")
