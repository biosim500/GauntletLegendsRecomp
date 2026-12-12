cd ~/gauntlet-legends
f=$(grep -rl "glabel $1" asm | head -1); echo "file: $f"
awk "/glabel $1/,/endlabel/" $f | sed -E "s#/\* [0-9A-F]+ (E[0-9A-F]+) [0-9A-F]+ \*/#\1#" | cut -c1-100 | head -${2:-40}
mips-linux-gnu-nm -S build/game.elf | grep -i "$1"
