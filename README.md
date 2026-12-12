# Gauntlet Legends Recompiled

Port nativo para PC de *Gauntlet Legends* (N64, USA), feito por recompilação estática com
[N64Recomp](https://github.com/N64Recomp/N64Recomp) em cima da decompilação
[Drahsid/gauntlet-legends](https://github.com/Drahsid/gauntlet-legends).
Usa N64ModernRuntime (librecomp + ultramodern) e o renderizador RT64.

O repositório não contém nada do jogo. A ROM (Gauntlet Legends (USA).z64) é sua.

## Estado

- Jogável: imagem (RT64), som (microcódigo de áudio próprio do jogo recompilado com RSPRecomp),
  save no Controller Pak (`gauntlet_legends.mpk` ao lado do executável, formato .mpk padrão).
- Controle: teclado (setas, X=A, C=B, Z=Z, Enter=Start, Q/W=L/R, I/J/K/L=botões C).
- Falta: DualSense/gamepad, linha preta rápida ao pegar uma chave.

## Estrutura

| Pasta | Conteúdo |
|---|---|
| `scripts/` | pipeline: `gen_syms.py` (descoberta de funções e imagem plana), `recomp_all.sh`, `fix_link_branches.py`, ferramentas de depuração |
| `recomp/` | configuração do N64Recomp (`gauntlet.toml`), do RSPRecomp (`aspMain.toml`) e listas de ajuste (`trim.txt`) |
| `libultra_names.txt` | endereços das funções libultra que o runtime reimplementa ou intercepta |
| `GauntletRecompiled/` | o executável: boot, TLB por alias de memória, render, input, Controller Pak |
| `patches/` | mudanças locais em N64ModernRuntime, N64Recomp e na decompilação |
| `DESIGN.md` | como o jogo usa a TLB e como o recomp emula |

## Como gerar

1. WSL (Ubuntu): clonar a decompilação em `~/gauntlet-legends` (commit `ab64e91`), aplicar
   `patches/gauntlet-legends-decomp.patch`, colocar a ROM e montar (build matching).
2. WSL: clonar N64Recomp em `~/N64Recomp` (commit `598ce20`), aplicar `patches/N64Recomp.patch`,
   compilar `N64Recomp` e `RSPRecomp`.
3. Windows: clonar Zelda64Recomp em `ext/Zelda64Recomp` (commit `b65c482`) com submódulos e aplicar
   `patches/N64ModernRuntime.patch` em `ext/Zelda64Recomp/lib/N64ModernRuntime` (commit `df7e820`).
4. WSL: `bash scripts/recomp_all.sh` (gera `recomp/RecompiledFuncs`) e, em `recomp/`,
   `~/N64Recomp/build/RSPRecomp aspMain.toml` (gera `recomp/rsp/aspMain.cpp`).
5. Windows (VS 2022 Build Tools): `powershell -ExecutionPolicy Bypass -File GauntletRecompiled\build.ps1`.
6. Rodar: `GauntletRecompiled\build\GauntletRecompiled.exe "<caminho da ROM>"`.
