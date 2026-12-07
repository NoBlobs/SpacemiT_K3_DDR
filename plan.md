<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Plano — Treinamento Independente de LPDDR5 (SpacemiT K3)

> **Público-alvo:** agente de IA executor. Siga as fases **na ordem**, sem pular
> gates, respeitando 100 % da Seção 1. docsClean em `2cff13d`. Leia `docsClean/` sob demanda (cada fase
> diz o quê). Revisado em 2026-12-06, após o experimento `022`.

---

## 0. Objetivo final ("Definition of Done")

Firmware livre (`GPL-2.0-or-later`) `build/train/train.{imem,dmem}.bin` para a
PMU ARCv2/EM das duas PHYs (`DDR0` `0xcb800000`, `DDR1` `0xcc800000`) capaz de:

1. Treinar a LPDDR5 **sozinho** (`Quickboot == 0`, `SequenceCtrl = 0x125f`),
   sem `CONFIG_K3_DDR_REF_ENVELOPE` e sem restaurar envelopes de referência.
2. Calibrar os dois controladores e os dois ranks (16 GiB a 6400 MT/s;
   compatível com 4800 MT/s).
3. Preencher as saídas do Message Block (`CsTestFail == 0`, `TrainedVREF*`,
   `TrainedDRAMDCA_*`, as 4 margens por rank, `CDD_*`).
4. **0 erros** no memtest de 16 GiB + `test_pattern` em **10 boots frios
   seguidos**; olhos abertos no `eyescan`; U-Boot e Linux sobem.
5. Ciclo completo: treinamento livre → persistência `DDRT` → quickboot livre
   (~9 ms) sem tabelas de teste no host.

---

## 1. Regras inegociáveis

### 1.1 Clean-room
1. `docsClean/` é **somente leitura**.
2. **Proibido** ler, executar de propósito, dar `hexdump`/`strings` ou desmontar
   firmware proprietário da PMU (`lp5_training_fw*`, `lp5_quickboot_*`, pacotes
   Synopsys/NXP/TF-A). Arquivos que os contêm só se editam pela estrutura de linhas.
3. **Proibido hardcodar resultados treinados.** Os envelopes de referência
   (`appendix-reference-envelope*.md`, `E1`–`K3`) servem só a testes no host,
   `tools/dump_diff.py` e fixtures de desenvolvimento.
4. Fontes permitidas: `docsClean/`, JEDEC JESD209-5, manuais ARCv2/EM, código
   host aberto do U-Boot e experimentos com **este** firmware.

### 1.2 Bancada
1. **Nunca** acesse MMIO da DPHY/PMU pelo Linux (`/dev/mem`).
2. **Nunca** grave `FSBL.bin` na SPI nem deixe o U-Boot salvar um `DDRT`
   experimental: zere o cabeçalho de `DDR_TRAINING_INFO_BUFF` antes de sair do
   SPL (já feito por `K3_DDR_FREE_VERIFY`). Gravações na SPI só com permissão.
3. Nunca edite bytes de `FSBL.bin`; gere sempre com `make fsbl`.
4. Cada run exige que o usuário **desligue/religue a placa em FDL**. Se o
   `fastboot stage` falhar, peça o power-cycle; não insista.
5. Comando padrão (console serial desta bancada = **`/dev/ttyUSB1`**):
   ```sh
   make check && make test && make fsbl FW=train FSBL_FRAG=configs/k3_freefw_verify.config
   SERIAL_PORT=/dev/ttyUSB1 tools/bench.sh /home/thalles/0-git/NoBlobs/u-boot_SpacemiT_K3/FSBL.bin <run> 60 "halting|DDR init aborted|U-Boot 20"
   ```
   O `FSBL.bin` gerado fica em `../u-boot_SpacemiT_K3/FSBL.bin`.

### 1.3 CPU ARCv2/EM (RF16)
1. `make check && make test` antes de todo `make fsbl` (`tools/audit.sh`).
2. Sem `r16`–`r25` (`-mrf16`); não mexa nas flags do `Makefile`; sem `-flto`.
3. CSRs só via `csr_rd`/`csr_wr` (16 bits); Message Block só via
   `MB_GET`/`MB_SET`/`mb_rd8`…; nunca `struct` sobre o Message Block.
4. `.data`/`.bss` < 24 KiB; nada grande na pilha; nunca zere
   `0x80000000`–`0x80002c63`.
5. `printf` do SPL não aceita `%llx`/`%llu`.

### 1.4 Registro
- Todo run relevante: `build/bench/<ts>-<nome>/` → `logsRefs/NNN-<nome>/`
  (próximo número livre: **`034`**) com `readme.md` (`logsRefs/TEMPLATE.md`) e
  linha em `logsRefs/README.md`. Perguntas para a docsClean vão em
  `docs/questions.md` (nunca listado em `docs/README.md`).
- Commit só quando o usuário pedir.

---

## 2. Onde estamos (2026-12-06)

### 2.1 Concluído (removido deste plano)

| Fase antiga | Entregue |
|---|---|
| 0 — Infra de teste no SPL | `K3_DDR_FREE_SEQ_CTRL`, `FREE_VERIFY`, `FREE_EYESCAN`, `FREE_BOOT`; fragments `k3_freefw_verify` / `stage_dump`; header `DDRT` zerado |
| 1 — Módulo ACSM | `src/train/acsm.{h,c}` + `tests/test_acsm.c` (burst `P0`, burst 1D `RDC`, MRW, NOP, ZQ, SRX, `acsm_repeat_20027`) |
| 3 — Motor de olho | `src/train/eye.h` (contorno 64 linhas, rejeição `< 5`, diamante/centroide, `eye_pack_rx_vref`) + `eye_stream.c` + `tests/test_eye.c` |
| — DevInit | `status = 0` nos dois PHYs; gate da SRAM ACSM corrigido (`020`, `021`) |
| — Quickboot com host | 10/10 boots limpos a partir de envelope (`019`), U-Boot sobe (`014`) |
| — Código dos estágios | `wrlvl.c`, `rxen.c`, `rddqs.c` (1D+2D), `wrdq.c` (+ fallback), `dca.c`, `mxrdlat.c`, orquestração em `main.c`, `compute_cdd()` |

### 2.2 O bloqueio

**Nenhum estágio de treinamento recebe retorno da DRAM.** O resultado de
comparação do PHY nunca reflete os dados:

| Evidência | Experimento |
|---|---|
| `0x01<d><l>b7` sempre `0`, mesmo com a DRAM comprovadamente viva (pós-quickboot) e atrasos de escrita errados de propósito (0..504) | `017`, `019` |
| `0x01<d>0bc` só depende de `b9`/`ba` (`0x1ff` com `0`, `0` com `1`), não do atraso | `021` |
| `0xbc = 0x1ff` tanto para padrão `0x0000` quanto `0xffff` (com `MR33/34` coerentes) | `022` |
| WrLvl `found = 0` e RxEn sem janela; o `status = 0` deles é só o fallback da tabela de pré-treinamento | `022` |

Hipótese principal: falta um **enable do caminho de comparação/feedback** no
PHY. Candidatos, por ordem:

1. Sequência de init de **19 entradas × 6 bytes** do WrLvl (`0x01f0a7..0x01ffbe`,
   `docsClean/07` "Per-stage hardware contracts"), cujos valores não conhecemos
   (pergunta **U3**).
2. Pré-condição `CSR[0x01<d><l>b5] = 1` **por lane**; hoje só escrevemos VREF em
   `0x01<d>fb5` por broadcast.
3. Algo fora da lista documentada → precisa do trace **Z1** (CSR/ACSM em ordem
   de um candidato RdDQS da referência).

### 2.3 Dívidas conhecidas no código

| Onde | Problema |
|---|---|
| `wrlvl.c`, `rxen.c`, `rddqs.c` | Retornam `TRAIN_OK` sem janela (falso positivo) |
| `rxen.c`, `rddqs.c` | Leem `0xbc` (resíduo da investigação); a spec manda `b7` |
| `rddqs.c` `rddqs_1d()` | Diagnóstico temporário `if (r == 0) { … 0x335 … return -1; }` ainda presente |
| `rddqs.c` 1D | Usa burst `P0`; spec: `Pattern = 4` (ou 7) = `acsm_load_burst_1d_rdc()`, laço interno de VREF `0x01<d>f10..13`, média com `50`/`51` |
| `rddqs.c` 2D | Laço externo = VREF (`b5`), interno = atraso; spec: externo `4e`/`4f`, interno `0x01<d>f10/12` (rank 0) / `11/13` (rank 1) |
| `rddqs.c` saída | Falta `0x01ffb5 = 0`, `0x01f056 = 0`, `0x020079 = 0`, pulso `0x0200a3` |
| `wrlvl.c` | Sem a sequência de 19 entradas (agora especificada em `2cff13d`, ver Fase A0) |
| `mxrdlat.c` | Usa burst `P0`; spec: sequência de 11 slots (`NOP`, `0x0c`, `0x60`, `0x20`) |
| `dca.c` | `phy_wrdca`/`dram_dfe` são esqueletos; `phy_rddca` parcial |
| `main.c` | Comentário do topo ("No stage is implemented yet") desatualizado |

---

## 3. Fases restantes

### Fase A0 — Aplicar o contrato do docsClean `2cff13d` (FAZER PRIMEIRO)

A docsClean `2cff13d` explica o bloqueio da §2.2. Nosso código diverge em:

| Onde | Hoje | Spec `2cff13d` |
|---|---|---|
| `rddqs.c`, `rxen.c` `b5` | `(vref << 10) \| 0x4001` | `(vref << 10) \| 0x0001` (bit 14 **não** no K3); bit 0 arma o `b7` |
| clear inicial | `0x01f0bb = 0x3ff → 0` | 5 escritas `0 → 0x1ff → 0x3ff → 0x1ff → 0` antes do 1º burst |
| `rddqs.c` (e `wrdq.c`) | `0x01f001 = 1` + `MR46 = 0x04` na varredura principal | `0x01f001 = 0`, `MR46 = 0` nas lanes 0..7; `1`/`0x04` só no passe DBI/lane 8 |
| `rddqs.c` `Pattern = 0` | escreve `MR33/34/31/32` | não escreve (WFF/RFF); MRs só para `RDC` |
| `rxen.c`, `rddqs.c` | leem `0xbc` | leem `b7`; `0xbc` nunca é usado |
| `rxen.c` | `b3 = b4 = 1`, `be = 1`, `MR46 = 4`, sem `b2` | `b3 = b4 = 0x1ff`, `b0 = 0x0100b0 \| 0x30`, `b2 = 1`, `be = 1 << lane`, laço fino + laço grosso de 32 passes, repack, `− 0x80` |
| `wrlvl.c` | só `MR18` + `0x2f0a0` por passo, sem init | pré-tabela, init de 19 entradas (`b9 = ba = 1`, `b5`/`be` nas lanes 0 e 4…), **one-shot ACSM a cada passo**, `0x020044`, `0x02003d/3e`, `0x020042 \|= 0x80`, pulsos `0x020079` |
| ordem | — | `LPCA` antes de `WrLvl`/`RxEn` (já é assim em `main.c`) |

**Tarefas**
1. Corrigir `rddqs.c` primeiro (`b5`, clear de 5 escritas, `0x01f001`/`MR46`,
   sem `MR31..34` no `Pattern = 0`, ler `b7`) e remover o diagnóstico `0x335`.
2. Run de RdDQS **após quickboot** (probe `0xa5`), com lane estragada de
   propósito: o `b7` tem que ir a `≠ 0` fora da janela.
3. Depois, `rxen.c` e `wrlvl.c` pelo contrato novo (Fase B).

**Gate A0:** `b7 ≠ 0` fora da janela e `0` dentro, pós-quickboot. Se passar,
pular a Fase A.

### Fase A — Achar o registrador de resultado real (só se A0 falhar)

**Objetivo:** provar qual CSR muda quando um dado lido está errado. Usa o único
estado em que sabemos que a DRAM responde: **pós-quickboot**.

**Leitura:** `docsClean/07` (seção "Hardware transfer-and-compare primitive");
`docs/hardware/dq-data-path.rst`; `logsRefs/019`, `021`, `022`.

**Tarefas**
1. Nova variante do probe (`configs/k3_freefw_qb_e1_probe.config`, flag `0xa5`
   em `Reserved00` → `SequenceCtrl = SEQ_RDDQS` após o quickboot):
   - armar como `rddqs_arm()` (PLL, padrão, MRs, `MR46`, `0x01f001`);
   - **caso bom:** `4e`/`4f` nos valores treinados → rodar burst 200..219;
     snapshot completo `0x01<d>0xx`/`0x01<d><l>xx` (offsets `0xa0..0xbf`) e
     `0x700xx`/`0x7f0xx`;
   - **caso ruim:** mover `4e` da lane 0 do dbyte 0 para `0` (fora da janela,
     ver `015`) → mesmo burst, mesmo snapshot;
   - repetir com `b9 = ba = 0` e `b9 = ba = 1`, e com burst `RDC` 1D
     (`acsm_load_burst_1d_rdc`), que só lê (não depende do `WFF`).
2. `tools/` : script que faz o diff dos dois snapshots no `mbox.txt`.
3. Registrar em `logsRefs/023-…`.

**Gate A:** existe um CSR cujo valor difere entre caso bom e ruim **só na lane
estragada**. → é o resultado de comparação; atualizar a doc
(`dq-data-path.rst`) e seguir para B.

**Se nada muda:** confirmado que falta um enable. Então, em paralelo:
- registrar **AA1/U3/Z1** objetivas em `docs/questions.md` e pedir a
  atualização da docsClean;
- testar, um por vez, os candidatos da §2.2 (`b5 = 1` por lane; bits de
  `0x01f0a7..0x01ffbe` que o reference deixa ≠ 0 no `E1`), sempre com o caso
  bom/ruim como juiz;
- se a docsClean não destravar, ir para a **Fase P** (plano B).

---

### Fase B — Estágios honestos e WrLvl/RxEn reais (Milestone M2, `0x0007`)

**Leitura:** `docsClean/07` (WrLvl, RxEn); `logsRefs/022`.

**Tarefas**
1. WrLvl, RxEn, RdDQS: retornar `TRAIN_FAIL` (e marcar `CsTestFail`) quando
   uma lane/dbyte ativa não tiver janela. **Fazer já, independe da Fase A.**
2. Voltar a ler o registrador provado na Fase A (`b7` pela spec).
3. WrLvl: adicionar a sequência de 19 entradas assim que U3 for respondida.
4. RxEn: lanes ativas (8/9) derivadas de `MR3`/`MR13`/`MR21`/`MR22`.
5. Remover o diagnóstico `0x335` e os demais `log_words(…ASSERT…)` de debug
   (ou movê-los para `HdtCtrl` detalhado).

**Gate B** (`CONFIG_K3_DDR_FREE_SEQ_CTRL=0x0007` + `k3_freefw_stage_dump.config`):
- `PMU ok` nos dois controladores;
- `0x01<d>00c/00d` treinados perto de `0x97..0x9c` e `0x01<d><l>24/25` ≠ 0 em
  todas as lanes (comparar com `E1` via `tools/dump_diff.py`);
- 3 runs com diferença ≤ ±3 taps. Registrar.

---

### Fase C — RdDQS conforme a spec (Milestone M3, `0x000f`)

**Leitura:** `docsClean/07` (compare primitive, 2D optimization, RdDQS);
`docsClean/09`.

**Tarefas**
1. 1D: `Pattern = 4` (7 se `0xe4..0xe6 ≠ 0`) com `acsm_load_burst_1d_rdc()`;
   externo `4e`/`4f` (0..127), interno `0x01<d>f10..13`; ponto médio da maior
   janela, média com `50`/`51`; restaurar os valores salvos do laço interno.
2. 2D (dois passes, `Pattern = 0`): externo `4e` (passo 1) / `4f` (passo 2),
   interno `0x01<d>f10/12` (rank 0) ou `11/13` (rank 1); `b5` com VREF por linha;
   commit `X_opt` direto em `4e`/`4f`, `eye_pack_rx_vref` em `10+r`/`12+r`.
3. Sequência de saída completa (§2.3) + `MR46 = 0`, `0x01f001 = 0`.
4. Passes extras quando `0x020011` salvo tem bit 6.

**Gate C** (`0x000f` + `k3_freefw_verify.config`):
- duração 2–4.5 s; 72 `4e/4f` em `~0x2d..0x4a` (±3 de `E1`); `50/51 = 0x35`;
  margens `RxClkDly`/`VrefDac` > 0;
- memtest: contar erros restantes (WrDq ainda em fallback). Registrar.

---

### Fase D — WrDq completo (Milestone M4, `0x001f`: primeira RAM independente)

**Leitura:** `docsClean/07` (WrDq); `docsClean/05` (`MR14`/`MR15`, `TX2D_*`).

**Tarefas**
1. Revisar `wrdq.c` contra a spec: 1D `Pattern = 0`, máscara
   `(0xff|0x1ff) | (MR22_A0[4] << 9)`, interno `0..211`; reconciliação
   `0x26`/`0x28` gated por `Disable2D`.
2. 2D quando `0x020011` bit 5 e `MR22_A0[4]`: VREF da DRAM via `MRW` `MR14`/`MR15`;
   commit em `0x26+r`, `0x28+r`, `0x1c/1e`, `0x22`, RMW `0x68..6e`;
   `TrainedVREFDQ*`, `TxDqDly_Margin`, `DeviceVref_Margin`.

**Gate D** (`0x001f` + `FREE_EYESCAN=y`): **memtest 0 erros em 16 GiB** +
`test_pattern` ok; `eyescan_stats.py` com janelas ~75–120 taps; 4 margens > 0.

---

### Fase E — DCA, MxRdLat e `0x125f` nativo (Milestone M5)

**Tarefas**
1. `MxRdLat`: sequência ACSM de 11 slots da spec (novo construtor em `acsm.h`
   + teste), menor latência aprovada + `DFIMRLMargin`.
2. `DRAM DCA` (`[6]`) e `PHY RdDCA` (`[7]`): completar conforme a spec
   (`0x01<d>062..65` saindo de `0x0366`); `PHY WrDCA` (`[8]`) e `DRAM DFE`
   (`[10]`) só se o host os habilitar.
3. Conferir a ordem de `main.c` com `docsClean/07` "Dependency model".
4. Atualizar o comentário do topo de `main.c`.

**Gate E:** `0x125f` sem override, 3.5–6.5 s, memtest 0 erros, boot até o
prompt do U-Boot com `FREE_BOOT=y` (header `DDRT` ainda zerado).

---

### Fase F — Quickboot standalone + 4800 MT/s

**Leitura:** `docsClean/11` (completo), `appendix-phypara-order.md`,
`docs/hardware/quickboot-sequence.rst`, `docs/uboot-spl/quickboot-host.rst`.

**Tarefas**
1. Mover para a PMU o que hoje o host faz (`k3_qb_pre_pmu`/`k3_qb_post_pmu`):
   Pass 1/2/3 a partir de `phypara` em `DMEM 0x58200`, `QBPll*`, recálculo de
   `0x90808`/`0x90813`, restauração da imagem ACSM, `0x2004e` amostrado
   preservado. Ordem já validada em `019` (ver `quickboot_run()`).
2. `imem ≤ 26 624 B` se a mesma imagem servir ao loader de quickboot.
3. 4800 MT/s: nenhuma fórmula fixa em 6400.

**Gate F:** quickboot sem assistência do host, ~9 ms, 0 erros (10 boots);
treinamento a 4800 MT/s com 0 erros.

---

### Fase G — Validação final (matriz V1–V7 de `docsClean/14`) e documentação

1. V1 `0x0001`; V2 `0x125f` 10 boots frios (±3 taps, 0 erros);
   V3 ciclo treinamento livre → `DDRT` → quickboot livre (**primeira gravação
   na SPI: pedir permissão ao usuário**); V4 envelope corrompido → retreino;
   V5 erro fatal `0xff`; V6 timeout; V7 Linux + `memtester`/`stress-ng`.
2. Logs verbosos só com `HdtCtrl` detalhado.
3. Atualizar `README.md` e `docs/firmware/*`, `docs/index.rst` (tabela de
   status), `logsRefs/`.

---

### Fase P — Plano B: treinamento por software (EM ANDAMENTO desde 2026-12-06)

As Fases A0 e A deram negativo: o `b7` não reage com o contrato da docsClean
`2cff13d` (`023`), e nenhum dos 5632 CSRs dos grupos `0x01`/`0x07`/`0x02` depende
da leitura estar certa (`024`). Treinar com leituras reais da CPU via DDRC,
como no `015`.

Ferramentas (U-Boot mainline, desde `035`): `U-Boot/configs/k3_free_planb.config`
= `SPL_K3_DDR_FREE_VERIFY` + `SPL_K3_DDR_FREE_SEQ_CTRL=0x1001` (DevInit + LPCA)
+ `SPL_K3_DDR_PMU_MBOX_LOG`, em `patches-experimental`; o código das varreduras
entra em `k3_ddr_free_verify()` (`drivers/ram/spacemit/k3/k3_ddr_verify.c`).
O override de `SequenceCtrl` regrava o message block inteiro em ordem crescente
(`docsClean/06`, `035`). Build e gravação: `docs/uboot-spl/build-and-stage.rst`;
imagem `build/uboot-k3_free_planb/spl/u-boot-spl-mkimage.bin`.

1. ✅ **Viabilidade (`025`; no mainline `035`):** com só DevInit + LPCA, o DDRC sobe e a CPU lê
   dados (não constantes): período de 64 bytes, releitura instável, escritas
   não chegam. Uma leitura ruim pode travar o barramento.
2. **RxEn por estabilidade (próximo):** no SPL, varrer `0x01<d><l>24/25`
   (rank 0 / 1) e, para cada ponto, ler N palavras duas vezes; o critério é a
   fração de palavras **iguais nas duas leituras** (não depende de escrita).
   Limitar leituras por ponto, imprimir antes de cada ponto (travamento).
   Confirmar antes se o PHY aceita escrita em `24/25` com o DDRC ativo.
3. **WrLvl + WrDq por escrita-e-leitura:** com leituras estáveis, varrer
   `0x01<d>00c/0d` (e `0x2a/2b`) e `0x01<d><l>26..29`; critério = palavra
   lida igual à escrita, por bit (como os contadores por bit do memtest).
4. **Leitura fina:** `4e`/`4f` por bit como no `015`; depois VREF RX
   (`0x01<d><l>10..13`) e VREF da DRAM (`MR14`/`MR15`).
5. **Fechar o ciclo:** gravar os valores achados no `phypara`/Message Block
   para o caminho normal (envelope `DDRT`, quickboot) e validar como nas Fases
   E–G.
6. Decidir com o usuário onde o código fica no fim (SPL ou PMU). Na PMU não há
   acesso à DRAM pela CPU; ficar no SPL é o caminho natural.

Seeds nunca vêm de `E1`: só da tabela de pré-treinamento, de cálculos ou das
próprias varreduras.

---

## 4. Checklist antes de cada run / commit

- [ ] `make check && make test && make fsbl …` retornaram `0`?
- [ ] `git -C docsClean status` vazio? Nenhum binário proprietário lido?
- [ ] Nenhum valor treinado de `E1` hardcodado no firmware?
- [ ] CSRs via `csr_rd`/`csr_wr`; Message Block via `MB_*`?
- [ ] Li o resultado de **todos** os dbytes antes de `0x01f0bb = 0x03ff → 0`?
- [ ] `0x07f065 = 0` escrito **depois** de `0x07<l>024..2b`? Stride `(l << 8)`?
- [ ] Antes de escrever na SRAM ACSM: `0x20041 = 0`, `0x2002a = 0`,
      `0x20037[6] = 1` (e mux restaurado antes de `0x20020 = 1`)?
- [ ] Estágio sem janela → `TRAIN_FAIL`, nunca `TRAIN_OK`?
- [ ] Header de `DDR_TRAINING_INFO_BUFF` zerado antes de sair do SPL?
- [ ] `SERIAL_PORT=/dev/ttyUSB1`?
- [ ] Run registrado em `logsRefs/NNN-*` + `README.md`?
