p='/mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts/gen_syms.py'
s=open(p).read()
if 'END_OVERRIDE' not in s:
    s=s.replace("blob=bytearray(0x1000)","""# Functions that branch into a shared tail inside another function: extend to cover it.
END_OVERRIDE={0xE0029D34:0xE002A260, 0xE002A0C4:0xE002A260}
blob=bytearray(0x1000)""",1)
    s=s.replace("        if sz>=4: funcs[a]=(n,sz)","        if a in END_OVERRIDE: sz=END_OVERRIDE[a]-a\n        if sz>=4: funcs[a]=(n,sz)")
    open(p,'w').write(s)
print('END_OVERRIDE[a]' in s)
