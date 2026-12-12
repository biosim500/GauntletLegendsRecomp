#!/bin/bash
# Find jal targets called with a0 = an OS_EVENT_* constant (4 SP, 5 SI, 9 DP, 14 PRENMI).
mips-linux-gnu-objdump -D -b binary -m mips:4300 -EB --adjust-vma=0xE0000400 ~/gauntlet-legends/files/game \
 | awk '{ins=$3" "$4; } /li\ta0,(4|5|9|14)$/ || /addiu\ta0,zero,(4|5|9|14)$/ {mark=NR} /jal\t/ { if (NR-mark<=2) print $4 } { if ($3=="jal" && NR-mark==-1) print $4 }' \
 | sort | uniq -c | sort -rn | head
