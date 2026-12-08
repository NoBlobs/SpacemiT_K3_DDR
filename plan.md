<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Plano — Treinamento Independente de LPDDR5 (SpacemiT K3)

> **Público-alvo:** agente de IA executor. Siga as fases **na ordem**, sem pular
> gates, respeitando 100 % da Seção 1. docsClean em `0058cbe`. Leia `docsClean/`
> sob demanda (cada fase diz o quê). Revisado em 2026-12-08, após os
> experimentos `040` e `041`.

---

## 0. Objetivo final ("Definition of Done")

Firmware livre (`GPL-2.0-or-later`) da PMU ARCv2/EM das duas PHYs (`DDR0`
`0xcb800000`, `DDR1` `0xcc800000`), compilado de `src/` pelo U-Boot mainline
(`patches-ddr`), capaz de:

1. Treinar a LPDDR5 **sozinho** (`Quickboot == 0`, `SequenceCtrl = 0x125f`),
   sem envelope de referência.
2. Calibrar os dois controladores e os dois ranks (16 GiB a 6400 MT/s;
   compatível com 4800 MT/s).
3. Preencher as saídas do Message Block (`CsTestFail == 0`, `TrainedVREF*`,
   `TrainedDRAMDCA_*`, as 4 margens por rank, `CDD_*`).
4. **0 erros** no memtest de 16 GiB em **10 boots frios seguidos**; U-Boot e
   Linux sobem.
5. Ciclo completo: treinamento livre → envelope `DDRT` no SPI
   (`bootinfo + 0x10000`) → quickboot livre lendo do SPI (já funciona com `E1`,
   `034`).

---

## 1. Regras inegociáveis

### 1.1 Clean-room
1. `docsClean/` é **somente leitura**; é a única fonte sobre o hardware. Relatos
   do time sujo colados no chat não são fonte: só vale o que entrou no
   docsClean.
2. **Proibido** ler, executar de propósito, dar `hexdump`/`strings` ou desmontar
   firmware proprietário da PMU (`lp5_training_fw*`, `lp5_quickboot_*`); nunca
   usar o `lpddr5_imem.bin` do fabricante.
3. **Proibido hardcodar resultados treinados.** Os envelopes de referência
   (`E1` …) servem só a testes no host, comparação e fixtures. Seeds vêm da
   tabela de pré-treinamento, de cálculos ou das próprias varreduras.
4. Fontes permitidas: `docsClean/`, JEDEC JESD209-5, manuais ARCv2/EM, código
   host aberto do U-Boot e experimentos com **este** firmware.

### 1.2 Bancada
1. **Nunca** acesse MMIO da DPHY/PMU pelo Linux (`/dev/mem`).
2. **Nunca** grave FSBL/SPL na SPI. Gravações na SPI só com permissão do
   usuário (o `E1` em `0x10000` foi autorizado, `034`).
3. Cada run exige que o usuário **desligue/religue a placa em FDL** (o `reset`
   do U-Boot não volta ao FDL). Se o `fastboot stage` falhar, peça o
   power-cycle; não insista.
4. Patches do U-Boot: sempre a partir do upstream limpo `3257d2b37be` com
   `git am` (sem branches locais no submódulo); ver
   `U-Boot/u-boot-upstream-patches/README.md` e
   `docs/uboot-spl/build-and-stage.rst`. Não commitar o ponteiro do submódulo
   com patches aplicados.
5. Build e run padrão (fragmento do experimento em `U-Boot/configs/`):
   ```sh
   make check && make test && make
   # build out-of-tree em build/uboot-<fragmento> (build-and-stage.rst),
   # com HOSTCFLAGS=-DOPENSSL_ENGINE_STUBS e DTC=/usr/bin/dtc
   SERIAL_PORT=/dev/serial/by-id/usb-FTDI_FT232R_USB_UART_A50285BI-if00-port0 \
     tools/bench.sh build/uboot-<fragmento>/spl/u-boot-spl-mkimage.bin rNN
   ```
   Confira que `lpddr5_imem.bin` do build do U-Boot é igual a
   `build/train/train.imem.bin`. Último run: **`r90`**.

### 1.3 CPU ARCv2/EM (RF16)
1. `make check && make test` antes de todo build de SPL.
2. Sem `r16`–`r25` (`-mrf16`); não mexa nas flags do `Makefile`; sem `-flto`.
3. CSRs só via `csr_rd`/`csr_wr` (16 bits); Message Block só via
   `MB_GET`/`mb_rd8`…; nunca `struct` sobre o Message Block.
4. Nada grande na pilha nem na DMEM (bursts grandes são gerados slot a slot,
   `acsm_load_gen()`); nunca zere `0x80000000`–`0x80002c63`.

### 1.4 Registro
- Todo run relevante: `build/bench/<ts>-rNN/` → `logsRefs/NNN-<nome>/`
  (próximo número livre: **`042`**) com `readme.md`, `inputs.sha256` e linha em
  `logsRefs/README.md`. Só logs do firmware de DDR em `logsRefs/`; outros logs
  do U-Boot em `U-Boot/logs/`.
- Perguntas para a docsClean em `docs/questions.md`: só as abertas; as
  respondidas saem (ficam no histórico do arquivo).
- Sem caminhos absolutos nos arquivos do projeto.
- Commit só quando o usuário pedir.

---

## 2. Onde estamos (2026-12-08)

### 2.1 Concluído

| Item | Entregue | Exp. |
|---|---|---|
| U-Boot mainline | séries community + `patches-ddr`/`ufs`/`usb`/`video` + `patches-experimental` | `029`–`035` |
| Quickboot livre do SPI | envelope `DDRT` lido de `0x10000`, CRC, memtest 0 erros, prompt do U-Boot | `034` |
| Override de `SequenceCtrl` | message block regravado inteiro em ordem crescente | `035` |
| Comparador do PHY vivo | contrato `d9daa53`: `0bc = 0x1ff`, `b7`/`b8` contadores de UI | `037` |
| DevInit / epílogo | contrato `c2f4224`/`e56f1e7`: swizzle identidade, `0x02f009`, epílogo global (sem o reenvio final de MRs) | `038` |
| LPCA | `status = 0` | — |
| **RxEn mode 0** | bursts de `e56f1e7`; **4 dbytes × 2 ranks treinam** seguindo o traço da referência (`0x045d`, `0x051f`, `0x04a1`, `0x045d`; faixa `E1` `0x044b..0x04fb`) | `040` |
| WrLvl (código) | sequência completa de `6c727d2` (por unidade, bursts A 30 / B 378 slots, roteamento do retorno, armação da Parte B, epílogo, restauração broadcast) | `039`–`041` |

### 2.2 Os bloqueios

1. **WrLvl Parte A não recebe o retorno da DRAM** (pergunta **AK1**). Com a
   sequência de `6c727d2`, `0x01<d>0aa` sobe igual em todos os dbytes até
   `0x503f` (sinal de retorno não conectado, `0058cbe`). No `r87` (firmware do
   commit `76a7bf7`), a unidade ChA R1 **ajustou de verdade** (`0x2000` →
   `0x1c1a`). Descartados em `041`: `0x02003d/3e`, `0x01ffbf`, `MR18` do outro
   rank, bit 7 do alvo, seleção de canal. A Parte B fica em `b7 = 0x10`.
2. **RdDQS:** o disparo do burst 1D leva **243 leituras de espera** depois do
   WrLvl (18 sem ele) e nenhum tap passa (pergunta **AJ2**; `0x020042/44 = 0`
   já é feito).

### 2.3 Dívidas conhecidas no código

| Onde | Problema |
|---|---|
| `rddqs.c` | `cmp_probe()` temporário (para a execução com `-1` depois do rank 0); 1D/2D ainda não revisados contra o contrato atual |
| `wrlvl.c`, `rxen.c`, `rddqs.c` | Retornam `TRAIN_OK` sem janela/lock (WrLvl sem lock hoje passa) |
| `wrlvl.c`, `rxen.c` | Logs de diagnóstico (`0x380`, `0x390`, `0x3a0`–`0x3c0`) a mover para `HdtCtrl` |
| `devinit.c` `devinit_epilogue()` | Falta o item 1: reenvio final dos MRs por rank + flush `CAS(WS_OFF)`/`PDE`/`DES` |
| `wrdq.c`, `mxrdlat.c`, `dca.c` | Não revisados contra o docsClean atual (`mxrdlat` usa burst `P0`; `dca` parcial) |
| `main.c` | Comentário do topo desatualizado |

---

## 3. Fases restantes

### Fase W — WrLvl com retorno (Milestone M2, `0x100f`)

**Leitura:** `docsClean/07` WrLvl (`6c727d2`, `0058cbe`); `logsRefs/040`, `041`.

**Tarefas**
1. Ver se a docsClean respondeu a AK1; se sim, aplicar e rodar.
2. Senão, **bisseção a partir do `r87`**: compilar o firmware de `76a7bf7`
   (worktree temporária), confirmar que ChA R1 ajusta; depois acrescentar os
   passos do `6c727d2` um por vez (suspeito principal: `0x01f00a = 1` do
   epílogo por unidade, nunca voltado a `0`; depois seleção de canal
   `0x020072/73/7a` + pulso `0x0200a3`, `MR18 | 0x80`, epílogo/restauração por
   unidade). Um run por passo; registrar em `logsRefs/042`.
3. Com a Parte A ajustando, conferir a Parte B (lock em 3–5 passos,
   `b7 0x10 → 0`).

**Gate W:** Parte A desce de forma diferente por dbyte (`~0x1c18..0x1c3a`) em
todas as unidades; Parte B trava; `0x01<d>02a/2b` perto de `0x0258..0x0280`
(comparação com `E1` só para validar); RxEn continua treinando os 4 dbytes.

### Fase C — RdDQS (Milestone M3, `0x100f` sem o probe)

**Leitura:** `docsClean/07` (compare primitive, data-eye burst, RdDQS 1D/2D,
handoff de `6c727d2`); `logsRefs/037`, `040`.

**Tarefas**
1. Resolver a AJ2: o disparo tem que voltar a ~18–22 leituras de espera depois
   do WrLvl/RxEn.
2. Com o probe, achar janela (`b7 == 0`) no `4e`; depois remover
   `cmp_probe()`.
3. 1D conforme a spec (`Pattern = 4`/`7`, laço externo `4e/4f`, interno
   `0x01<d>f10..13`, ponto médio, média com `50/51`); depois 2D (dois passes,
   `Pattern = 0`, VREF).
4. Retornar `TRAIN_FAIL` sem janela.

**Gate C:** 72 `4e/4f` em `~0x2f..0x4a`; margens > 0; duração plausível.

### Fase D — WrDq (Milestone M4, `0x101f`: primeira RAM independente)

**Leitura:** `docsClean/07` WrDq, oscilador WCK2DQI/WCK2DQO (`c2f4224`);
`docsClean/05` (`MR14`/`MR15`).

**Tarefas**
1. Revisar `wrdq.c` contra a spec (1D `Pattern = 0`, máscara, interno `0..211`;
   2D com VREF da DRAM); provavelmente gera perguntas (bursts em halfwords).
2. Osciladores WCK2DQI/WCK2DQO: `0x01<d>00c/00d` e `0x01<d>015/016`, e
   `0x0000a4 = 1`.

**Gate D:** `0x101f` + memtest (`SPL_K3_DDR_FREE_VERIFY`): **0 erros em
16 GiB**.

### Fase E — MxRdLat, DCA, epílogo e `0x125f` nativo (Milestone M5)

1. `MxRdLat`: sequência de 11 slots da spec; commit em `0x02000d` e
   `0x01<d>000` (`0x0004`).
2. `DRAM DCA` / `PHY RdDCA` conforme a spec; `PHY WrDCA`/`DRAM DFE` só se
   habilitados.
3. Epílogo global item 1 (reenvio final de MRs por rank + flush).
4. Ordem de `main.c` contra o "Dependency model" do `docsClean/07`.

**Gate E:** `0x125f` sem override, memtest 0 erros, boot até o prompt do
U-Boot.

### Fase F — Persistência e quickboot

1. U-Boot proper grava o envelope `DDRT` do treino livre no SPI (como
   `save_ddr_training_info()`), **com permissão do usuário**; o SPL já lê.
2. Quickboot totalmente na PMU (hoje o host faz Pass 1/2/3, `QBPll*`).
3. 4800 MT/s: nenhuma fórmula fixa em 6400.

**Gate F:** treino livre → `DDRT` → quickboot livre, 0 erros (10 boots);
treino a 4800 MT/s com 0 erros.

### Fase G — Validação final e documentação

1. Matriz V1–V7 de `docsClean/14` (10 boots frios ±3 taps, envelope corrompido
   → retreino, `0xff`, timeout, Linux + `memtester`).
2. Logs verbosos só com `HdtCtrl` detalhado.
3. Atualizar `README.md`, `docs/firmware/*`, `docs/index.rst`, `logsRefs/`.

### Fase P — Plano B: treinamento por software (PAUSADO)

Pausado desde que o comparador do PHY respondeu (`037`) e o RxEn treinou
(`040`). Ferramentas prontas no mainline (`k3_free_planb.config`,
`k3_free_planb_rxen.config`, `k3_ddr_free_verify()`); estado em `025`, `035`,
`036`. Retomar só se o plano A travar sem resposta da docsClean.

---

## 4. Checklist antes de cada run / commit

- [ ] `make check && make test && make` retornaram `0`?
- [ ] U-Boot aplicado a partir de `3257d2b37be`? `lpddr5_imem.bin` do build =
      `build/train/train.imem.bin`?
- [ ] `git -C docsClean status` limpo? Nenhum binário proprietário lido?
- [ ] Nenhum valor treinado de `E1` no firmware?
- [ ] CSRs via `csr_rd`/`csr_wr`; Message Block via `MB_*`?
- [ ] Antes de escrever na SRAM ACSM: escrita protegida e verificada
      (`acsm_write_verified()`/`acsm_load_gen()`)?
- [ ] Li o resultado de **todos** os dbytes antes do clear de `0x01f0bb`?
- [ ] Placa religada em FDL? `SERIAL_PORT` = FT232 por id?
- [ ] Run registrado em `logsRefs/NNN-*` + `README.md`; perguntas novas em
      `docs/questions.md`?
