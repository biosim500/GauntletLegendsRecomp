#!/bin/bash
# Trim functions that run into data, then recompile (twice, since trimming can expose more).
S=/mnt/c/Users/biosi/Downloads/GauntletRecomp/scripts
for i in 1 2; do python3 $S/trim_invalid.py; bash $S/recomp_all.sh | tail -1; done
