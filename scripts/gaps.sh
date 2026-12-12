cd ~/gauntlet-legends
mips-linux-gnu-nm -n --defined-only build/game.elf | awk '$2~/[Tt]/ && $3 ~ /^func_/ && $3 !~ /NON_MATCHING/ {print substr($1,1,8)}' | sort -u > /tmp/all
awk '{print $1}' /mnt/c/Users/biosi/Downloads/GauntletRecomp/libultra_names.txt | tr A-F a-f | sort > /tmp/named
awk '$1>="e0098000" && $1<"e00a3000"' /tmp/all | comm -23 - /tmp/named | tr a-f A-F | paste -sd' '
