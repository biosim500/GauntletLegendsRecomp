# bltzal/bgezal always write ra (PC+8), even when not taken. Hand-written audio code uses
# "bltzal $zero" to read the PC; N64Recomp only emits the call, so set ra explicitly.
import re, sys, glob
pat = re.compile(r'^(\s*)// 0x([0-9A-F]{8}): (bltzal|bgezal) ')
n = 0
for f in glob.glob(sys.argv[1] + '/*.c'):
    out = []
    changed = False
    for line in open(f):
        out.append(line)
        m = pat.match(line)
        if m:
            out.append(f'{m.group(1)}ctx->r31 = (gpr)(int32_t)0x{int(m.group(2),16)+8:08X}u;\n')
            n += 1; changed = True
    if changed:
        open(f, 'w').writelines(out)
print(f"link-branch ra fixes: {n}")
