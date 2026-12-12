# disassemble N words at address in game segment: dis.sh ADDR N
cd ~/gauntlet-legends
off=$(( 0x$1 - 0xE0000400 ))
dd if=files/game bs=1 skip=$off count=$(( ${2:-16}*4 )) status=none > /tmp/d.bin
mips-linux-gnu-objdump -D -b binary -m mips:4300 -EB --adjust-vma=0x$1 /tmp/d.bin | tail -n +8 | cut -c1-70
