# Gauntlet Legends Recompiled

[![Buy me a brazilian coffee](https://img.buymeacoffee.com/button-api/?text=Buy%20me%20a%20brazilian%20coffee&emoji=&slug=biosim&button_colour=FFDD00&font_colour=000000&font_family=Lato&outline_colour=000000&coffee_colour=ffffff)](https://www.buymeacoffee.com/biosim)

Port nativo para PC de *Gauntlet Legends* (N64, USA), feito por recompilação estática com
[N64Recomp](https://github.com/N64Recomp/N64Recomp) em cima da decompilação
[Drahsid/gauntlet-legends](https://github.com/Drahsid/gauntlet-legends).
Usa N64ModernRuntime (librecomp + ultramodern) e o renderizador RT64.

O repositório não contém nada do jogo. A ROM (Gauntlet Legends (USA).z64) é sua.

## Estado

- Jogável: imagem (RT64), som (microcódigo de áudio próprio do jogo recompilado com RSPRecomp),
  save no Controller Pak (`gauntlet_legends.mpk` ao lado do executável, formato .mpk padrão).
- Controle: até 4 controles e teclado (jogador 1). Os botões podem ser trocados em Controles, no launcher.
- Mods: arquivos `.nrm` (formato do N64Recomp) na pasta de mods, ligados em Mods, no launcher. Kit para criar mods em `mod-sdk/`.
- Menu dentro do jogo: Esc ou o botão Back/Create do controle abre Gráficos, Som e Controles por cima do jogo, que continua rodando sem receber os botões; quase todas as opções de gráficos valem na hora.
- Fontes em alta resolução (opcional): o RT64 carrega um pacote de texturas da pasta `textures` ao lado do executável. Como ele sai da arte do jogo, não vem no repositório: rode o jogo uma vez com `GAUNTLET_DUMP_TEXTURES=<pasta>` até as legendas e os menus aparecerem e depois `tools\make_hd_textures.ps1 -Dump <pasta> -Pack build\textures`. As texturas refeitas estão em `tools/hd_textures.txt`.
- [RecompLauncher](https://recomplauncher.com): o `recomplauncher.json` vai no zip da release. Aberto por ele, o jogo recebe a ROM, pula o launcher próprio e guarda tudo (save, configurações, mods, log) na pasta que ele indicar.
- [Recomp Achievements](https://github.com/elripalda/RecompAchievements): a biblioteca já está no jogo e só funciona aberto pelo RecompLauncher. A lista de conquistas ainda está sendo feita.
- Release: `GauntletRecompiled\package.ps1` compila e monta o zip portátil em `dist\`.
- Falta: DualSense (fica para um mod).

## Estrutura

| Pasta | Conteúdo |
|---|---|
| `scripts/` | pipeline: `gen_syms.py` (descoberta de funções e imagem plana), `recomp_all.sh`, `fix_link_branches.py`, ferramentas de depuração |
| `recomp/` | configuração do N64Recomp (`gauntlet.toml`), do RSPRecomp (`aspMain.toml`) e listas de ajuste (`trim.txt`) |
| `libultra_names.txt` | endereços das funções libultra que o runtime reimplementa ou intercepta |
| `GauntletRecompiled/` | o executável: boot, TLB por alias de memória, render, input, Controller Pak |
| `patches/` | mudanças locais em N64ModernRuntime, N64Recomp e na decompilação |
| `mod-sdk/` | kit de mods: cabeçalhos, script de build e um exemplo (ver `mod-sdk/README.md`) |
| `DESIGN.md` | como o jogo usa a TLB e como o recomp emula |

## Como gerar

1. WSL (Ubuntu): clonar a decompilação em `~/gauntlet-legends` (commit `ab64e91`), aplicar
   `patches/gauntlet-legends-decomp.patch`, colocar a ROM e montar (build matching).
2. WSL: clonar N64Recomp em `~/N64Recomp` (commit `598ce20`), aplicar `patches/N64Recomp.patch`,
   compilar `N64Recomp` e `RSPRecomp`.
3. Windows: clonar Zelda64Recomp em `ext/Zelda64Recomp` (commit `b65c482`) com submódulos e aplicar
   `patches/N64ModernRuntime.patch` em `ext/Zelda64Recomp/lib/N64ModernRuntime` (commit `df7e820`) e
   `patches/rt64.patch` em `ext/Zelda64Recomp/lib/rt64` (commit `23cab60`).
4. WSL: `bash scripts/recomp_all.sh` (gera `recomp/RecompiledFuncs`) e, em `recomp/`,
   `~/N64Recomp/build/RSPRecomp aspMain.toml` (gera `recomp/rsp/aspMain.cpp`).
5. Windows (VS 2022 Build Tools): `powershell -ExecutionPolicy Bypass -File GauntletRecompiled\build.ps1`.
6. Rodar: `GauntletRecompiled\build\GauntletRecompiled.exe`. O launcher abre primeiro: escolha a ROM
   (ou deixe `Gauntlet Legends (USA).z64` ao lado do executável, que ela é instalada sozinha), ajuste
   gráficos, som e idioma, e clique em Iniciar. A ROM e o `config.ini` ficam em
   `%LOCALAPPDATA%\GauntletRecompiled`, junto com o `log.txt` da última execução (o programa não abre console; rodado de
   um terminal, o log aparece nele). Com "Pular o launcher" ligado, segure Shift ao abrir para vê-lo de novo.
   Em Gráficos > Proporção, "Expandir" dá widescreen de verdade: a visão 3D fica mais larga e os quatro
   painéis de jogador do HUD vão para as bordas da tela sem esticar (patch do RT64, ver `patches/rt64.patch`).
   A tela de título e os menus têm arte 2D em 4:3: ficam centralizados, com barras pretas dos lados (o 3D
   deles também fica na área 4:3); só os painéis vão para as bordas. Nesse modo a janela abre em 16:9.

## Licença

GPL-3.0 (veja `LICENSE`), a mesma do N64ModernRuntime e do Zelda64Recomp, de onde vem o renderizador da
interface (`GauntletRecompiled/src/ui/ui_renderer_rt64.cpp` e os shaders `Interface*.hlsl`). Este repositório não
contém nada do jogo: é preciso ter a sua própria cópia da ROM. Gauntlet Legends é marca dos seus respectivos donos;
este projeto não tem ligação com eles.
