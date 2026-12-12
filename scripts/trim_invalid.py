# Add every function that failed with "Unhandled instruction: ..." (trailing data) to recomp/trim.txt.
import re, os
R='/mnt/c/Users/biosi/Downloads/GauntletRecomp/recomp'
log=open(R+'/recomp.log').read()
new=set(re.findall(r'Unhandled instruction: \S+\nError in recompiling (\S+),', log))
p=R+'/trim.txt'
old=set(l.strip() for l in open(p) if l.strip()) if os.path.exists(p) else set()
open(p,'w').write(''.join(n+'\n' for n in sorted(old|new)))
print('trim: added', len(new-old), 'total', len(old|new))
