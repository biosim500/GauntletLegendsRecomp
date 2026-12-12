cd ~/gauntlet-legends
for f in A25A0 99020 98E20 98F40 98DE0 9E580 9EEF0; do echo "== $f: $(grep -m1 -oE 'glabel \S+' asm/game/$f.s) $(grep -c tlbwi asm/game/$f.s) tlbwi"; done
echo; grep -lE "^glabel (osMapTLB|osUnmapTLB|osMapTLBRdb)" -r asm/game | head
F=$(grep -m1 -oE 'glabel \S+' asm/game/98F40.s | cut -d' ' -f2)
echo "callers of $F:"; grep -rln "jal *$F" asm | head
