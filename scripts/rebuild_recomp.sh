python3 /mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts/patch_recomp.py; python3 /mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts/patch_recomp2.py; python3 /mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts/patch_recomp3.py
export PATH="$HOME/toolsvenv/bin:/usr/bin:/bin"
cd ~/N64Recomp && cmake --build build --target N64Recomp 2>&1 | grep -E "error|Linking" | head
