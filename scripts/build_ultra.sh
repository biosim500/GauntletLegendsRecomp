# Compile every ultralib source with KMC GCC into ~/ultra_objs/<ver>/
U=~/gauntlet-legends/ultralib; G=~/gauntlet-legends/tools/gcc_kmc/linux/2.7.2
export COMPILER_PATH=$G PATH=$G:/usr/bin:/bin
for V in L K J; do
 O=~/ultra_objs/$V; mkdir -p $O; n=0
 for f in $(cd $U/src && find os io libc gu sched vimodes sp gt -name '*.c' -o -name '*.s' | grep -E '\.(c|s)$'); do
  out=$O/$(echo $f | tr / _).o
  cd $U/src/$(dirname $f)
  if [[ $f == *.s ]]; then $G/gcc -x assembler-with-cpp -w -nostdinc -c -G 0 -mgp32 -mfp32 -DMIPSEB -D_LANGUAGE_ASSEMBLY -D_MIPS_SIM=1 -D_ULTRA64 -mips3 -D_MIPS_SZLONG=32 -DF3DEX_GBI -DBUILD_VERSION=VERSION_$V -DNDEBUG -I $U -I $U/include -I $U/include/compiler/gcc -I $U/include/PR -I $U/src $(basename $f) -o $out 2>/dev/null
  else $G/gcc -w -nostdinc -c -G 0 -mgp32 -mfp32 -D_LANGUAGE_C -mips3 -O3 -D_MIPS_SZLONG=32 -D__USE_ISOC99 -DF3DEX_GBI -DBUILD_VERSION=VERSION_$V -DNDEBUG -I . -I $U -I $U/include -I $U/include/compiler/gcc -I $U/include/PR -I $U/src $(basename $f) -o $out 2>/dev/null; fi
  [ -f $out ] && n=$((n+1))
 done; echo "$V: $n objs"
done
