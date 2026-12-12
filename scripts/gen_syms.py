# Build a flat decompressed binary + N64Recomp symbols TOML from the matching build.
import subprocess, os
HOME=os.path.expanduser('~'); GL=HOME+'/gauntlet-legends'; OUT='/mnt/c/Users/biosi/Downloads/GauntletRecomp/recomp'
names={}
for l in open('/mnt/c/Users/biosi/Downloads/GauntletRecomp/libultra_names.txt'):
    a,n=l.split(); names[int(a,16)]=n
blp=OUT+'/blacklist.txt'
BL=set(l.strip() for l in open(blp) if l.strip()) if os.path.exists(blp) else set()
segs=[('game',0xE0000400),('Transitions',0xE0800000),('Tower',0xE0860000),('Boss',0xE0880000)]

def scan_end(data, vram, a, limit):
    """Real end of a function: last jr $ra (+delay) past every forward branch target."""
    import struct
    maxt=a; pc=a
    while pc+8<=limit:
        w=struct.unpack('>I',data[pc-vram:pc-vram+4])[0]
        op=w>>26; rs=(w>>21)&31; rt=(w>>16)&31
        off=((w&0xFFFF)^0x8000)-0x8000
        if op in (4,5,6,7,20,21,22,23) or (op==1 and rt in (0,1,2,3,16,17,18,19)) or (op==17 and rs==8):
            maxt=max(maxt, pc+4+off*4)
        elif op==2:
            t=(pc&0xF0000000)|((w&0x3FFFFFF)<<2)
            if a<=t<limit: maxt=max(maxt,t)
        if w==0x03E00008 and pc>=maxt:
            return pc+8
        pc+=4
    return limit

# Functions that branch into a shared tail inside another function: extend to cover it.
END_OVERRIDE={0xE0029D34:0xE002A260, 0xE002A0C4:0xE002A260, 0xE00017BC:0xE0001878}
# rom 0x1000: tiny stub section at the real boot vram (librecomp maps the first 1MB of rom there).
# The real segments start past that 1MB window so librecomp never registers them at the wrong address.
_eo=OUT+'/end_overrides.txt'
if os.path.exists(_eo):
    for _l in open(_eo):
        _p=_l.split()
        if len(_p)==2: END_OVERRIDE[int(_p[0],16)]=int(_p[1],16)
# Functions whose symbol size runs into trailing data (N64Recomp hit an INVALID word): cut them
# at the real end found by scan_end. Filled by trim_invalid.py from recomp.log.
_tp=OUT+'/trim.txt'
TRIM=set(l.strip() for l in open(_tp) if l.strip()) if os.path.exists(_tp) else set()
blob=bytearray(0x1000) + bytes.fromhex('03E0000800000000'); toml=[]
toml.append('[[section]]\nname = ".boot_stub"\nrom = 0x1000\nvram = 0x80200000\nsize = 0x8\n\nfunctions = [\n    { name = "boot_stub", vram = 0x80200000, size = 0x8 },\n]\n')
blob += bytes(0x110000 - len(blob))
SEGDATA={seg:(vram,open(f'{GL}/files/{seg}','rb').read()) for seg,vram in segs}
def word_at(a):
    for v,d in SEGDATA.values():
        if v<=a<v+len(d)-3: return int.from_bytes(d[a-v:a-v+4],'big')
    return None
# Every jal target or data pointer that looks like a function entry: a stack-frame prologue, or right after
# "jr ra; <delay>". Splat sometimes folds such functions into the previous symbol.
jal_targets=set()
for v,d in SEGDATA.values():
    for o in range(0,len(d)-3,4):
        w=int.from_bytes(d[o:o+4],'big')
        if w>>26==3: t=((v+o)&0xF0000000)|((w&0x3FFFFFF)<<2)   # jal target
        elif 0xE0000000<=w<0xE1000000 and w%4==0: t=w            # function pointer in data
        else: continue
        tw=word_at(t); pw=word_at(t-8)
        if tw is None: continue
        if ((tw>>16)==0x27BD and (tw&0x8000)) or pw==0x03E00008: jal_targets.add(t)
# Addresses built in code with lui/addiu (%hi/%lo) that point at a leaf-looking function: a run of
# plausible instructions ending in "jr ra" (e.g. qsort comparators placed right after string data).
VALID_OPS={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,17,20,21,22,23,24,25,26,27,32,33,34,35,36,37,38,39,40,41,42,43,46,47,49,53,55,57,61,63}
def looks_like_leaf(t):
    for k in range(0,0x400,4):
        w=word_at(t+k)
        if w is None or (w>>26) not in VALID_OPS: return False
        if w==0x03E00008: return k>0
    return False
for v,d in SEGDATA.values():
    hi={}
    for o in range(0,len(d)-3,4):
        w=int.from_bytes(d[o:o+4],'big'); op=w>>26
        if op==15: hi[(w>>16)&31]=(w&0xFFFF)<<16                      # lui rt,hi
        elif op==9 and ((w>>21)&31) in hi:                              # addiu rt,rs,lo
            t=(hi[(w>>21)&31]+(((w&0xFFFF)^0x8000)-0x8000))&0xFFFFFFFF
            if 0xE0000000<=t<0xE1000000 and t%4==0 and t not in jal_targets and looks_like_leaf(t):
                pw=word_at(t-8)
                if pw==0x03E00008 or (word_at(t-4) or 0)==0 or (word_at(t-4)>>26) not in VALID_OPS: jal_targets.add(t)
        if w==0x03E00008 or op==2: hi={}
for seg,vram in segs:
    data=SEGDATA[seg][1]
    rom=len(blob); blob+=data
    while len(blob)%16: blob.append(0)
    end=vram+len(data)
    starts=set(); known={}; fnames={}
    nm=subprocess.run(['mips-linux-gnu-nm','-S','-n','--defined-only',f'{GL}/build/{seg}.elf'],capture_output=True,text=True).stdout
    for l in nm.splitlines():
        p=l.split()
        if len(p)==4: a,sz,t,n=int(p[0],16),int(p[1],16),p[2],p[3]
        elif len(p)==3: a,sz,t,n=int(p[0],16),0,p[1],p[2]
        else: continue
        if not (vram<=a<end): continue
        base=n.replace('.NON_MATCHING','')
        if base.startswith(('D_','B_','func_','jtbl_')) or a in names: starts.add(a)
        # Data labels that start with a stack-frame prologue (addiu $sp,$sp,-N) are real functions
        # splat could not disassemble.
        is_prologue=False
        if base.startswith('D_') and a%4==0 and a+4<=end:
            w=int.from_bytes(data[a-vram:a-vram+4],'big')
            is_prologue=(w>>16)==0x27BD and (w&0x8000)!=0
        if (base.startswith('func_') or a in names or is_prologue) and a%4==0:
            fnames[a]=names.get(a,base)
            if sz>=8 and t in 'Tt' and '.NON_MATCHING' not in n: known[a]=max(known.get(a,0),sz)
    split=set()
    for t in jal_targets:
        if vram<=t<end and t not in fnames:
            fnames[t]=f'func_{seg}_{t:08X}_jal'; starts.add(t); split.add(t)
    order=sorted(starts)
    nxt={a:(order[i+1] if i+1<len(order) else end) for i,a in enumerate(order)}
    funcs={}
    for a,n in fnames.items():
        if n in BL: continue
        sz=known[a] if a in known else scan_end(data, vram, a, nxt[a])-a
        inner=[t for t in split if a<t<a+sz]
        # (no cut: the inner entry point is registered as its own, overlapping function)
        if n in TRIM: sz=min(sz, scan_end(data, vram, a, a+sz)-a)
        sz&=~3
        if a in END_OVERRIDE: sz=END_OVERRIDE[a]-a
        if sz>=4: funcs[a]=(n,sz)
    # Extend functions whose last instruction pair is not a terminator (jr ra / unconditional j or b
    # + delay slot): the symbol size cut off code (often the epilogue), which leaks the stack.
    def is_term(w):
        op=w>>26
        return w==0x03E00008 or op==2 or (w>>16)==0x1000   # jr ra, j, b (beq zero,zero)
    fstarts=sorted(funcs); extended=0
    for i,a in enumerate(fstarts):
        n,sz=funcs[a]
        # Skip following "functions" that are not real entries (no prologue, never called or
        # pointed to): splat sometimes splits an epilogue off as its own symbol.
        j=i+1
        while j<len(fstarts):
            b=fstarts[j]; wb=int.from_bytes(data[b-vram:b-vram+4],'big')
            if b in jal_targets or ((wb>>16)==0x27BD and (wb&0x8000)): break
            j+=1
        limit=fstarts[j] if j<len(fstarts) else end
        last=a+sz-8
        if last<a or is_term(int.from_bytes(data[last-vram:last-vram+4],'big')) or a in END_OVERRIDE: continue
        se=scan_end(data, vram, a, limit)
        if se>a+sz: funcs[a]=(n,se-a); extended+=1
    print(seg, 'extended', extended)
    # Fill gaps: code right after a function's "jr ra; <delay>" that no symbol covers is reached
    # through computed pointers (lui/addiu), so make each such gap a function too.
    fstarts=sorted(funcs)
    for i,a in enumerate(fstarts):
        g=a+funcs[a][1]
        limit=fstarts[i+1] if i+1<len(fstarts) else end
        if g>=limit or int.from_bytes(data[g-8-vram:g-4-vram],'big')!=0x03E00008: continue
        while g<limit and int.from_bytes(data[g-vram:g+4-vram],'big')==0: g+=4   # skip padding
        if g+8>limit or g in funcs: continue
        sz=scan_end(data, vram, g, limit)-g
        if sz>=8: funcs[g]=(f'func_{seg}_{g:08X}_gap',sz)
    toml.append(f'[[section]]\nname = ".{seg}"\nrom = 0x{rom:X}\nvram = 0x{vram:X}\nsize = 0x{len(data):X}\n\nfunctions = [')
    for a in sorted(funcs):
        n,sz=funcs[a]; toml.append(f'    {{ name = "{n}", vram = 0x{a:X}, size = 0x{sz:X} }},')
    toml.append(']\n')
    print(seg, len(funcs), 'functions')
open(f'{OUT}/gauntlet_flat.bin','wb').write(blob)
open(f'{OUT}/gauntlet.syms.toml','w').write('\n'.join(toml))
