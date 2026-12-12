# DEBUG ONLY: wrap every direct call in the recompiled C with a stack-pointer balance check.
# Undo by re-running recomp_all.sh.
import re, glob, sys
R = sys.argv[1]
pat = re.compile(r'^(\s+)([A-Za-z_][A-Za-z_0-9]*)\(rdram, ctx\);$', re.M)
skip = {'recomp_unrecompiled_function'}
for f in glob.glob(R + '/funcs_*.c'):
    s = open(f).read()
    if 'sp_mismatch' in s: continue
    def rep(m):
        ind, fn = m.group(1), m.group(2)
        if fn in skip: return m.group(0)
        return f'{ind}{{ uint32_t __s = (uint32_t)ctx->r29; {fn}(rdram, ctx); if ((uint32_t)ctx->r29 != __s) sp_mismatch("{fn}", __s, (uint32_t)ctx->r29); }}'
    s = pat.sub(rep, s)
    s = s.replace('#include "funcs.h"', '#include "funcs.h"\nvoid sp_mismatch(const char* fn, uint32_t before, uint32_t after);', 1)
    open(f, 'w', newline='\n').write(s)
print('ok')
