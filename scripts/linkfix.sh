export PATH="$HOME/.cargo/bin:$HOME/gauntlet-legends/.venv/bin:/usr/local/bin:/usr/bin:/bin"
cd ~/gauntlet-legends
for ov in boot game Transitions Boss Tower; do
  : > files/syms/undefined_funcs.$ov.manual_fix
  for o in $(find build/$ov -name '*.o'); do mips-linux-gnu-nm -u $o; done | awk '{print $2}' | sort -u > /tmp/und
  git show HEAD:files/syms/undefined_funcs.$ov.txt 2>/dev/null > /tmp/orig || : > /tmp/orig
  cat /tmp/orig files/syms/undefined_syms*.$ov.txt files/syms/undefined_funcs_auto.$ov.txt files/syms/*.boot.txt $( [ $ov != game ] && echo files/syms/*.game.txt ) 2>/dev/null | grep -oE '^[A-Za-z_0-9]+' | sort -u > /tmp/def
  { cat /tmp/orig; comm -23 /tmp/und /tmp/def | perl -ne 'chomp; print "$_ = 0x$1;\n" if /((?:E0|80)[0-9A-F]{6})(?:_[0-9A-F]+)?$/'; } > files/syms/undefined_funcs.$ov.txt
  rm files/syms/undefined_funcs.$ov.manual_fix
  echo "$ov: $(wc -l < files/syms/undefined_funcs.$ov.txt) lines"
done
ninja 2>&1 | grep -iE "undefined|FAILED|OK|Good|Bad|differ|error" | cut -c1-200 | head -20
