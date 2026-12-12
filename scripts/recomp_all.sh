# Regenerate symbols, recompile, and clean up writes to $zero (only appear in data mis-read as code).
set -e
R=/mnt/c/Users/biosi/Downloads/GauntletRecomp/recomp
python3 /mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts/gen_syms.py
rm -rf $R/RecompiledFuncs; mkdir $R/RecompiledFuncs
cd $R && ~/N64Recomp/build/N64Recomp gauntlet.toml > recomp.log 2>&1 || { tail -5 recomp.log; exit 1; }
sed -i -E 's#^(\s*)0 = (.*);$#\1/* write to $zero dropped: \2 */#' $R/RecompiledFuncs/*.c
sed -i -E "s/, \.got_ram_addr = std::nullopt//g" $R/RecompiledFuncs/recomp_overlays.inl
python3 /mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts/fix_link_branches.py $R/RecompiledFuncs
echo "stubs: $(grep -c '^\[Stub\]' recomp.log)"
