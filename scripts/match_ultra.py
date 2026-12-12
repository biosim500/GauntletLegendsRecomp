import subprocess, struct, glob, os, sys, collections
HOME=os.path.expanduser('~'); GL=HOME+'/gauntlet-legends'
def sh(*a): return subprocess.run(a,capture_output=True,text=True).stdout
def text_and_syms(obj):
    raw=subprocess.run(['mips-linux-gnu-objcopy','-O','binary','-j','.text',obj,'/dev/stdout'],capture_output=True).stdout
    syms=[]
    for l in sh('mips-linux-gnu-nm','-S','--defined-only',obj).splitlines():
        p=l.split()
        if len(p)==4 and p[2] in 'Tt': syms.append((p[3],int(p[0],16),int(p[1],16)))
    rel=set()
    sec=None
    for l in sh('mips-linux-gnu-objdump','-r',obj).splitlines():
        if l.startswith('RELOCATION RECORDS FOR'): sec=l
        elif sec and '[.text]' in sec and l[:1].isdigit() or (sec and '[.text]' in sec and l[:1] in 'abcdef'):
            try: rel.add(int(l.split()[0],16)&~3)
            except: pass
    return raw,syms,rel
def mask(w,reloc):
    op=w>>26
    if reloc or op in (2,3): return w & (0xFC000000 if op in (2,3) else 0xFFFF0000)
    return w
# game functions
gelf=GL+'/build/game.elf'
graw=subprocess.run(['mips-linux-gnu-objcopy','-O','binary','--only-section=.text*',gelf,'/dev/stdout'],capture_output=True).stdout
gsyms={}
base=None
for l in sh('mips-linux-gnu-nm','-n','--defined-only',gelf).splitlines():
    p=l.split()
    if len(p)==3 and p[1] in 'Tt' and p[2].startswith('func_'): gsyms[int(p[0],16)]=p[2]
addrs=sorted(gsyms)
# read words straight from game segment file (decompressed, vram 0xE0000400)
gbin=open(GL+'/files/game','rb').read(); GV=0xE0000400
def gword(a): o=a-GV; return struct.unpack('>I',gbin[o:o+4])[0]
gfuncs=[]
for i,a in enumerate(addrs):
    end=addrs[i+1] if i+1<len(addrs) else a+4
    gfuncs.append((a,end-a,gsyms[a]))
results={}
for V in ['L','K','J']:
    for obj in glob.glob(f'{HOME}/ultra_objs/{V}/*.o'):
        raw,syms,rel=text_and_syms(obj)
        for name,off,size in syms:
            if size<12: continue
            lw=[struct.unpack('>I',raw[off+k:off+k+4])[0] for k in range(0,size,4)]
            lm=[mask(w,(off+k*4) in rel) for k,w in enumerate(lw)]
            for a,gsz,gname in gfuncs:
                if gsz<size or gsz>size+64: continue
                ok=True
                for k in range(len(lw)):
                    g=gword(a+k*4); r=(off+k*4) in rel
                    if mask(g,r)!=lm[k]: ok=False;break
                if ok: results.setdefault(a,set()).add((name,V))
for a in sorted(results):
    names=sorted({n for n,v in results[a]}); vers=''.join(sorted({v for n,v in results[a]}))
    print(f'{a:08X} {gsyms[a]} -> {",".join(names)} [{vers}]')
print(len(results),'matched',file=sys.stderr)
