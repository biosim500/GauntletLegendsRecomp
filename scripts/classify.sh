#!/bin/bash
# For each unnamed function in the libultra area, print size, HW registers touched and calls made.
T=/mnt/c/Users/biosi/Downloads/GauntletRecomp/recomp/gauntlet.syms.toml
N=/mnt/c/Users/biosi/Downloads/GauntletRecomp/libultra_names.txt
grep -oE 'name = "func_game_E00(9[89A-F]|A[01])[0-9A-F]*_[0-9A-F]*", vram = 0x[0-9A-F]*, size = 0x[0-9A-F]*' $T | while read -r l; do
  a=$(echo "$l" | sed -E 's/.*vram = 0x([0-9A-F]+).*/\1/'); s=$(echo "$l" | sed -E 's/.*size = 0x([0-9A-F]+).*/\1/')
  e=$(printf "%X" $((0x$a + 0x$s)))
  d=$(mips-linux-gnu-objdump -D -b binary -m mips:4300 -EB --adjust-vma=0xE0000400 --start-address=0x$a --stop-address=0x$e ~/gauntlet-legends/files/game | grep -P '^\s+e0')
  hw=$(echo "$d" | grep -oP 'lui\t\w+,0x(a4[0-9a-f]{2}|bfc0)' | sed 's/.*,//' | sort -u | tr '\n' ' ')
  calls=$(echo "$d" | grep -oP 'jal\t0x\K\w+' | sort -u | while read c; do n=$(grep -i "^$c " $N | cut -d' ' -f2); echo -n "${n:-$c} "; done)
  echo "$a sz=$s hw=[$hw] calls=[$calls]"
done
