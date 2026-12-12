# Gauntlet Legends Recomp: design da memória virtual (TLB)

## Como o jogo usa a TLB

1. **Boot** (`src/boot/1050.c`, `MapTLB`): invalida as 32 entradas e mapeia a entrada 30 como
   página de 4 MB: `0xE0000000-0xE03FFFFF` → física `0x000000`. O `game` é descomprimido em
   `0xE0000400`, ou seja, na física `0x400` (o mesmo que `0x80000400`).
2. **Carregador de overlays** (`game/0.s`, perto de `0xE0000700-0xE0000930`): para cada overlay
   (`Tower` em `0xE0860000`, `Transitions` em `0xE0800000`, `Boss` em `0xE0880000`):
   - aloca memória no heap (endereço físico = `ptr & 0xFFFFFF`);
   - pega um índice livre da TLB (`func_game_E00004E4`);
   - chama `osMapTLB` duas vezes, de forma que `vram` (campo `+0x18` da entrada do ROM file table)
     aponte para o bloco alocado. O tamanho da página vem da tabela `D_game_E00009B0`;
   - no descarregamento, chama `osUnmapTLB` com esses índices (`0xE0000914`, `0xE0000924`).

Funções libultra identificadas:

| Endereço   | Função           |
|------------|------------------|
| E0099220   | osMapTLB         |
| E00993E0   | osUnmapTLB       |
| E0099420   | osUnmapTLBAll    |
| E0099340   | osSetIntMask     |

São só esses dois pontos de chamada de `osMapTLB` no jogo inteiro. O mapeamento é sempre linear por
entrada, sem truques de alias.

## Esquema no recomp

- **TLB por software**: 32 entradas `{vaddr, size, paddr, valid}` no runtime.
- **Substituir** `osMapTLB`, `osUnmapTLB` e `osUnmapTLBAll` (e o `MapTLB` do boot) por funções C que
  atualizam essa tabela (lista `[[patches.func]]` / funções ignoradas no TOML do N64Recomp).
- **Macros de memória**: `MEM_*(off, base)` passam a calcular o endereço assim:
  - `addr < 0xC0000000` → `addr - 0x80000000` (caminho normal, rápido);
  - `addr >= 0xC0000000` → procura na TLB por software (cache da última entrada usada) → física.
- **Funções dos overlays**: o N64Recomp gera as funções com a vram (`0xE08xxxxx`). O runtime
  registra as funções da seção pela **vram** quando `osMapTLB` mapeia a faixa do overlay e as
  remove no `osUnmapTLB`. Assim `jal` e ponteiros de função resolvem sem tradução.
- **Entrada**: o boot (`0x80200000`) só faz DMA, inflate e a TLB. O mais simples é pular o boot e
  começar direto no entrypoint do `game`, com o runtime descomprimindo o `game` em `rdram+0x400` e
  instalando a página de 4 MB.

## Próximos passos

1. Identificar o restante da libultra no `game` (DMA, cache, threads) para a lista de funções
   substituídas.
2. Escrever `gauntlet.toml` (ELF combinado dos segmentos e overlays com vram própria).
3. Rodar o N64Recomp, montar o projeto runtime (N64ModernRuntime + RT64) com as macros acima.
