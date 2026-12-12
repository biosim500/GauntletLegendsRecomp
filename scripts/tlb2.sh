cd ~/gauntlet-legends
for F in func_game_E0099420_99020 func_game_E0099220_98E20 func_game_E0099340_98F40; do
 echo "#### $F"; grep -rn -B14 "jal *$F" asm/game/3250.s asm/game/7250.s asm/game/0.s 2>/dev/null | grep -E "lui|addiu|ori|jal|li " | tail -14
done
