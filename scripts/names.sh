cd ~/gauntlet-legends
echo "named game funcs:"; grep -rhoE "^glabel \S+" asm/game src 2>/dev/null | grep -v "func_" | head -40
echo; ls src src/* | head -30
echo; find . -name "symbol_addrs*" -not -path "./.venv/*" | head
echo; grep -c "glabel" -r asm/game | awk -F: '{s+=$2} END {print s " glabels total in game"}'
