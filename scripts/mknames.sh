# Unambiguous libultra matches inside the library region -> rename list
awk '{a=strtonum("0x"$1); n=$4} $0 !~ /,/ && a>=0xE0098000 && $4!="corrupted" {print $1, n}' ~/ultra_matches.txt | sed 's/\[.*//' > /tmp/m
cat /tmp/m
{ cat /tmp/m; printf "E0099220 osMapTLB\nE00993E0 osUnmapTLB\nE0099420 osUnmapTLBAll\nE0099340 osSetIntMask\n"; } | sort -u > /mnt/c/Users/biosi/Downloads/GauntletRecomp/libultra_names.txt
wc -l /mnt/c/Users/biosi/Downloads/GauntletRecomp/libultra_names.txt
