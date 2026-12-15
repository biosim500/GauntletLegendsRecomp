# Kit de mods do Gauntlet Legends: Recompiled

Os mods são arquivos `.nrm`. Cada um tem código MIPS que o jogo carrega ao iniciar e recompila na hora. Um mod pode:

- **substituir** uma função do jogo (`RECOMP_PATCH`);
- **rodar código antes ou depois** de uma função do jogo (`RECOMP_HOOK` / `RECOMP_HOOK_RETURN`);
- **ler e escrever a memória** do jogo pelos endereços do N64 (os de `0xE0000000` em diante também funcionam);
- **escrever no log** do jogo (`recomp_print`).

O formato é o do [N64Recomp](https://github.com/N64Recomp/N64Recomp), o mesmo dos mods do Zelda 64: Recompiled.

## Instalar um mod

1. No launcher, abra **MODS** e clique em **ABRIR PASTA DE MODS**. A pasta é `%LOCALAPPDATA%\GauntletRecompiled\mods`.
2. Copie o `.nrm` para lá e clique em **ATUALIZAR LISTA**.
3. Ligue o mod e inicie o jogo. Os mods ligados ficam salvos em `mods.json`.

## O que precisa para criar mods

- O **LLVM** (clang e ld.lld), em <https://github.com/llvm/llvm-project/releases>. O script também procura em `C:\Program Files\LLVM\bin`.
- O **RecompModTool**. Para compilá-lo, rode uma vez, na raiz do projeto (precisa do Visual Studio 2022 Build Tools):

  ```powershell
  powershell -ExecutionPolicy Bypass -File .\GauntletRecompiled\tools\build_modtool.ps1
  ```

- O arquivo de símbolos `syms/gauntlet.syms.toml`. O `build_mod.ps1` copia de `recomp/gauntlet.syms.toml` quando ele falta.

## Compilar o exemplo

```powershell
powershell -ExecutionPolicy Bypass -File .\mod-sdk\build_mod.ps1 -Mod .\mod-sdk\examples\swap-ab
```

O resultado fica em `examples\swap-ab\build\gauntlet_example_swap_ab.nrm`. Esse exemplo troca os botões A e B de todos os controles. Ele engancha na função que o jogo chama logo depois de ler os controles e mexe no vetor de `OSContPad` que o jogo acabou de preencher.

## Criar o seu

Copie `examples/swap-ab` para uma pasta nova e mude:

- **`mod.toml`:**
  - `id` (único, sem espaços), `display_name`, `version`, `authors` e as descrições;
  - `mod_filename`, que é o nome do `.nrm`;
  - se a pasta não estiver em `mod-sdk/examples`, o caminho de `func_reference_syms_file`.
- **`src/*.c`:** o código. Todos os `.c` de `src/` são compilados.

Mantenha `game_id = "gauntlet_legends"` e `minimum_recomp_version = "0.1.0"`.

### Os atributos (`include/modding.h`)

| Atributo | O que faz |
|---|---|
| `RECOMP_PATCH` | A função substitui a do jogo de mesmo nome. A assinatura precisa ser a mesma. |
| `RECOMP_FORCE_PATCH` | Igual, mas vence se outro mod também substituir a mesma função. |
| `RECOMP_HOOK("nome")` | Roda antes da função `nome`, com os mesmos argumentos. |
| `RECOMP_HOOK_RETURN("nome")` | Roda logo depois de `nome` retornar. |
| `RECOMP_IMPORT("*", decl)` | Usa uma função do jogo para mods, como `recomp_print`, `recomp_alloc` e `recomp_free`. Com o id de outro mod no lugar de `"*"`, usa uma função exportada por ele. |
| `RECOMP_EXPORT` | Deixa outros mods chamarem esta função. |
| `RECOMP_DECLARE_EVENT` / `RECOMP_CALLBACK` | Eventos entre mods. |

### Nomes das funções do jogo

As funções estão em `syms/gauntlet.syms.toml`. As da libultra têm o nome original (por exemplo `guMtxF2L`). As outras se chamam `func_<segmento>_<endereço>_<offset>`, como `func_game_E000A0F0_9CF0`. A decompilação ainda não deu nome a quase nada, então descobrir o que cada uma faz faz parte do trabalho:

- O código recompilado (`recomp/RecompiledFuncs`) mostra cada função em C, com os endereços originais nos comentários.
- `recomp_print` no log ajuda a saber quando um gancho roda. O log fica em `%LOCALAPPDATA%\GauntletRecompiled\log.txt`.

Algumas funções da libultra são substituídas pelo runtime: as de controle, VI, áudio, tarefas do RSP e outras. Ganchos nelas não rodam. Engate na função do jogo que as chama.

### Limites

- Os overlays (`Transitions`, `Tower`, `Boss`) só ficam na memória enquanto o jogo os usa, então ganchos neles só rodam nesse período. Ganchos em overlays ainda não foram testados.
- Não há menu de opções para mods dentro do jogo por enquanto: `config_schema` no `mod.toml` é ignorado pelo launcher.
