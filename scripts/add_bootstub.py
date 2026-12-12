p='/mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts/gen_syms.py'
s=open(p).read()
if 'boot_stub' not in s:
    s=s.replace("blob=bytearray(0x1000); toml=[]   # N64Recomp exige o entrypoint em rom 0x1000",
"""# rom 0x1000: tiny stub section at the real boot vram (librecomp maps the first 1MB of rom there).
# The real segments start past that 1MB window so librecomp never registers them at the wrong address.
blob=bytearray(0x1000) + bytes.fromhex('03E0000800000000'); toml=[]
toml.append('[[section]]\\nname = ".boot_stub"\\nrom = 0x1000\\nvram = 0x80200000\\nsize = 0x8\\n\\nfunctions = [\\n    { name = "boot_stub", vram = 0x80200000, size = 0x8 },\\n]\\n')
blob += bytes(0x110000 - len(blob))""")
    open(p,'w').write(s)
print('boot_stub' in s)
