cd ~/gauntlet-legends
mkdir -p files; [ -f files/baserom.z64 ] || mv baserom.z64 files/baserom.z64
sed -i 's/def __init__(self, rom_start, rom_end, type, name, vram_start, args, yaml):/def __init__(self, rom_start, rom_end, type, name, vram_start, args, yaml, **kwargs):/; s/super().__init__(rom_start, rom_end, type, name, vram_start, args=args, yaml=yaml)/super().__init__(rom_start, rom_end, type, name, vram_start, args=args, yaml=yaml, **kwargs)/' tools/splat_ext/glz.py
grep -n "kwargs" tools/splat_ext/glz.py
