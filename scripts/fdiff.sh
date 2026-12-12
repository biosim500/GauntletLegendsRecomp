#!/bin/bash
# Diff two functions of the game segment: fdiff.sh A B N
S=/mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts
bash $S/dis.sh $1 $3 | cut -f2- | sed -E "s/0xe0[0-9a-f]+/X/g" > ~/fa.txt
bash $S/dis.sh $2 $3 | cut -f2- | sed -E "s/0xe0[0-9a-f]+/X/g" > ~/fb.txt
diff ~/fa.txt ~/fb.txt
