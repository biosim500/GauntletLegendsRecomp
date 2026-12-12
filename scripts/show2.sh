cd ~/gauntlet-legends
f=$(grep -rl " $1 " asm/game | head -1); echo "file: $f"
n=$(grep -n " $1 " $f | head -1 | cut -d: -f1)
sed -n "$((n-6)),$((n+${2:-25}))p" $f | sed -E "s#/\* [0-9A-F]+ (E[0-9A-F]+) [0-9A-F]+ \*/#\1#" | cut -c1-100
