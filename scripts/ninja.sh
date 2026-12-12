export PATH="$HOME/.cargo/bin:$HOME/gauntlet-legends/.venv/bin:/usr/local/bin:/usr/bin:/bin"
cd ~/gauntlet-legends && ninja -k 0 2>&1 | grep -iE "error|FAILED|undefined|OK|fail" | head -30
