p='/mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts/gen_syms.py'
s=open(p).read()
if 'def scan_end' not in s:
    helper='''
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
'''
    s=s.replace("blob=bytearray(0x1000)", helper+"\nblob=bytearray(0x1000)",1)
    s=s.replace("        sz=known.get(a, nxt[a]-a)\n","        sz=known[a] if a in known else scan_end(data, vram, a, nxt[a])-a\n")
    open(p,'w').write(s)
print('scan_end(data' in s)
