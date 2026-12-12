set -e
export PATH="$HOME/.local/bin:/usr/local/bin:/usr/bin:/bin"
cd ~
[ -d toolsvenv ] || python3 -m venv toolsvenv
toolsvenv/bin/pip install -q cmake ninja
export PATH="$HOME/toolsvenv/bin:$PATH"
cd N64Recomp
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build --target N64Recomp RSPRecomp 2>&1 | tail -3
ls -la build/N64Recomp build/RSPRecomp
