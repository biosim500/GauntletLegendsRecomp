# From N64Recomp's out-of-function branch warnings, extend functions whose branch targets lie
# shortly after their end (code the size heuristic cut off). Far targets stay as runtime stubs.
import re, os
R='/mnt/c/Users/biosi/Downloads/GauntletRecomp/recomp'
funcs=[(int(m.group(2),16),int(m.group(3),16),m.group(1)) for m in re.finditer(r'name = "(\S+)", vram = 0x([0-9A-F]+), size = 0x([0-9A-F]+)',open(R+'/gauntlet.syms.toml').read())]
byname={n:(a,sz) for a,sz,n in funcs}
starts=sorted(a for a,_,_ in funcs)
ov={}
if os.path.exists(R+'/end_overrides.txt'):
    for l in open(R+'/end_overrides.txt'):
        a,e=l.split(); ov[int(a,16)]=int(e,16)
changed=0
for m in re.finditer(r'Function (\S+) is branching outside of the function \(to 0x([0-9A-F]+)\)',open(R+'/recomp.log').read()):
    n,t=m.group(1),int(m.group(2),16)
    if n not in byname: continue
    a,sz=byname[n]; end=a+sz
    if t>=end and t-end<0x800:
        nxt=[s for s in starts if s>t]
        newend=nxt[0] if nxt else t+4
        if ov.get(a,0)<newend: ov[a]=newend; changed+=1
open(R+'/end_overrides.txt','w').write(''.join(f'{a:08X} {e:08X}\n' for a,e in sorted(ov.items())))
print('changed',changed)
