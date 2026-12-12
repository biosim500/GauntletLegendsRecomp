cd ~/gauntlet-legends/asm
echo "callers osMapTLB:"; grep -rn "jal *func_game_E0099220_98E20" . | cut -c1-90
echo "callers unmap:"; grep -rn "jal *func_game_E00993E0_98FE0\|jal *func_game_E0099420_99020" . | cut -c1-90
sed -n 255,310p game/0.s | sed -E "s#/\* [0-9A-F]+ (E[0-9A-F]+) [0-9A-F]+ \*/#\1#" | cut -c1-100
