R=/mnt/c/Users/biosi/Downloads/GauntletRecomp/recomp; touch $R/blacklist.txt
for i in $(seq 1 400); do
  python3 /mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts/gen_syms.py >/dev/null
  out=$(cd $R && ~/N64Recomp/build/N64Recomp gauntlet.toml 2>&1)
  f=$(echo "$out" | grep -oE "Error recompiling \S+" | head -1 | awk '{print $3}')
  if [ -z "$f" ]; then echo "DONE after $i runs"; echo "$out" | tail -5; break; fi
  if grep -qx "$f" $R/blacklist.txt; then echo "STUCK on $f"; echo "$out" | grep -m3 -E "Unhandled|Error"; break; fi
  echo "$f  # $(echo "$out" | grep -m1 -E 'Unhandled|Invalid|error' )" >> $R/blacklist.log
  echo "$f" >> $R/blacklist.txt
done
wc -l $R/blacklist.txt; ls $R/RecompiledFuncs | wc -l
