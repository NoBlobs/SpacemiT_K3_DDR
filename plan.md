<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Plano — Treinamento Independente de LPDDR5 (SpacemiT K3)

> **Público-alvo:** agente de IA executor. Siga as fases **na ordem**, sem pular
> gates, respeitando 100 % da Seção 1. docsClean em `5abb35f`. Leia `docsClean/`
> sob demanda (cada fase diz o quê). Revisado em 2026-12-14 após o
> [experimento 056](logsRefs/056-rdc-grid/readme.md). **Próximo teste: `r107` (fase C).**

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
   Compare `lpddr5_{imem,dmem}.bin` do U-Boot com `build/train/train.{imem,dmem}.bin`
   **da mesma árvore de fontes**. Confira que o SPL contém ambas as imagens.
   Em variantes, guarde o diff relativo à base, o fragmento e os hashes do SPL,
   IMEM e DMEM. Última execução confirmada: **`r106`**. Transferência de `r92` sem confirmação.

### 1.3 CPU ARCv2/EM (RF16)
1. `make check && make test` antes de todo build de SPL.
2. Sem `r16`–`r25` (`-mrf16`); não mexa nas flags do `Makefile`; sem `-flto`.
3. CSRs só via `csr_rd`/`csr_wr` (16 bits); Message Block só via
   `MB_GET`/`mb_rd8`…; nunca `struct` sobre o Message Block.
4. Nada grande na pilha nem na DMEM (bursts grandes são gerados slot a slot,
   `acsm_load_gen()`); nunca zere `0x80000000`–`0x80002c63`.

### 1.4 Registro
- Todo run relevante: `build/bench/<ts>-rNN/` → `logsRefs/NNN-<nome>/`
  (próximo número livre: **`057`**) com `readme.md`, `inputs.sha256` e linha em
  `logsRefs/README.md`. Só logs do firmware de DDR em `logsRefs/`; outros logs
  do U-Boot em `U-Boot/logs/`.
- Perguntas para a docsClean em `docs/questions.md`: só as abertas; as
  respondidas saem (ficam no histórico do arquivo).
- Sem caminhos absolutos nos arquivos do projeto.
- Commit só quando o usuário pedir.

---

## 2. Onde estamos (2026-12-12)

### 2.1 Evidências disponíveis

| Item | Entregue | Exp. |
|---|---|---|
| U-Boot mainline | séries community + `patches-ddr`/`ufs`/`usb`/`video` + `patches-experimental` | `029`–`035` |
| Quickboot livre do SPI | envelope `DDRT` lido de `0x10000`, CRC, memtest 0 erros, prompt do U-Boot | `034` |
| Override de `SequenceCtrl` | message block regravado inteiro em ordem crescente | `035` |
| Comparador do PHY vivo | contrato `d9daa53`: `0bc = 0x1ff`, `b7`/`b8` contadores de UI | `037` |
| DevInit / epílogo | contrato `c2f4224`/`e56f1e7`: swizzle identidade, `0x02f009`, epílogo global (sem o reenvio final de MRs) | `038` |
| LPCA | `status = 0` | — |
| RxEn mode 0 | PMU0 reportou máscara `0xf` nos dois ranks em `r91`. Revalidar após o lock do WrLvl. | `040`, `042` |
| WrLvl | Sequência por unidade de `6c727d2` implementada em `5f2f616`. A reprodução parcial de `r87` usou a versão anterior `76a7bf7`. | `039`–`042` |

### 2.2 Controles anteriores a `b8c0866`

**AK1 — WrLvl.** Na PMU0, ChA R1 foi a única unidade com resposta
diferenciada. Os pares abaixo são **dbyte 0 / dbyte 1** de `0x01<d>0aa`
na mesma amostra. Em `0x3a1`, ler a metade alta da palavra de cada dbyte.

| Run | Após 9 bursts (`0x3c1`) | Fim da Parte A (`0x3a1`) | Máscara de lock B |
|---|---|---|---|
| `r87` | `1c38 / 1c18` | `2000 / 1c1a` | `0` |
| `r88`–`r90` | `2408 / 2408` | `503f / 503f` | `0` |
| [`r91`](logsRefs/042-wrlvl-r87-repro/r91/serial.log) | `1c38 / 1c18` | `2000 / 1c18` | `0` |

Em `r91`, ChA R0 e ChB R0/R1 chegaram a `0x503f` nos dois dbytes
ativos. Nenhuma unidade obteve lock B, apesar do status zero da etapa.
O experimento `041` variou `0x02003d/3e`, `0x01ffbf`, MR18 e a máscara
de canal em unidades distintas. As combinações testadas não recuperaram
a resposta. Ainda faltam comparações na mesma unidade com uma variável por vez.

**AJ2 — RdDQS.** Nos 64 pontos por run da tag `0x370`, a contagem foi
18 em `r81`–`r84`, 243 em `r85`–`r88`, 244 em `r89`–`r90` e 243 em
`r91`. O [`r84`](logsRefs/039-wrlvl-standin-2574eaf/readme.md) já tinha
WrLvl com bursts provisórios. A mudança coincide com a troca dos bursts
e da lista de CSRs salvos em `r85`. Em `r91`, os 64 disparos terminaram
sem janela. Após a varredura, `cmp_probe()` retorna `-1` por projeto. A etapa 3
reporta status 1, a PMU envia `0xff` e o SPL registra `-110`. Esse erro
posterior não demonstra timeout do ACSM.

### 2.3 Dívidas conhecidas no código

| Onde | Problema |
|---|---|
| `rddqs.c` | `cmp_probe()` temporário (para a execução com `-1` depois do rank 0); 1D/2D ainda não revisados contra o contrato atual |
| `wrlvl.c`, `rxen.c`, `rddqs.c` | WrLvl agora retorna `TRAIN_PARTIAL` sem lock. Revisar os caminhos sem janela de RxEn e RdDQS antes de validar o treino. |
| `wrlvl.c`, `rxen.c` | Logs de diagnóstico (`0x380`, `0x390`, `0x3a0`–`0x3c0`) a mover para `HdtCtrl` |
| `devinit.c` `devinit_epilogue()` | Falta o item 1: reenvio final dos MRs por rank + flush `CAS(WS_OFF)`/`PDE`/`DES` |
| `wrdq.c`, `mxrdlat.c`, `dca.c` | Não revisados contra o docsClean atual (`mxrdlat` usa burst `P0`; `dca` parcial) |
| `main.c` | Comentário do topo desatualizado |

---

## 3. Fases restantes

### Fase W — WrLvl com retorno (Milestone M2, `0x100f`)

**Experimento 043.** A [nova especificação](docsClean/appendix-wrlvl-rdc.md)
substitui a bisseção inicialmente prevista. Ela manda preservar `01f00a`
antes do sync e zerá-lo durante o roteamento em cada unidade. A ordem
agora é A0, B0, A1, B1. Os comandos MR18 têm marcadores por rank e fase.
A Parte A usa 26 slots e a B usa 376. As palavras de A para R1 e de B
para ambos os ranks eram provisórias até `5abb35f`.

**Resultado r93.** B0, A1 e B1 responderam na Parte A. A0 saturou em
`503f`. Parte B sem lock em todas as unidades, `b7/b8 = 0010/0000`
nos 11 passos. RxEn reportou `0xf` nos dois ranks. Em R0, limpar 210
reduziu as esperas de 188 para 18, mas `0bc = 0`. Com 18 slots houve
recepção e falha em todas as lanes nos 64 taps. Nenhuma janela válida.

**Resultado r95.** Zerar `020042/44` antes do primeiro sync recuperou
a resposta de A0 (`3408/3408` → `2002/1c18`). As quatro unidades agora
diferenciam na Parte A em um boot. Nenhum lock B nos 11 passos.

**Resultado r96.** Bit 3 confirmado em A/B (`101c`), sem lock B.
RxEn R0 reportou sucesso com máscara `e` após 40 passes. Variante retirada.

**Resultado r97.** IMEM e DMEM de r95 confirmadas, hash do SPL diferente.
RxEn voltou a f/f, sem lock B. A regressão de r96 ainda requer repetição
para atribuir causa. Depois de r97, RxEn mode 0 passou a exigir todos os
dbytes ativos por rank e omitir a escrita final nos que não travaram.

**Resultado r98.** RxEn atualizado, máscaras f/f em 16 passos e status 0.
O caminho parcial e/f foi testado apenas no host. Nenhum lock B.

**Resultado r99 (049).** R1 curto com stop 209, 188 → 18 esperas
após zerar 210. Sem recepção nos dois casos. Variante retirada.

**Resultado r100 (050).** Na lane 0, b5 seleciona os dbytes ativos.
Só neles b7 sobe para 0x10 e permanece até o fim. bc/bd zerados no
primeiro disparo, significado pendente para este modo.

**Resultado r101 (051).** As 88 leituras diretas coincidiram com x[d].
Todos os dbytes atingiram coarse 9 ou 10, sem transição de b7. A leitura
não comprova o efeito elétrico do atraso.

**Resultado r102 (052).** Sem incremento após o último disparo, os oito
valores finais são o último atraso testado menos 0x20. RxEn subiu 0x80
nos dbytes 0, 1 e 3 em ambos os ranks e permaneceu igual no 2. Máscaras
f/f em 18 passos. Parte B sem lock, TRAIN_PARTIAL mantido.

**Resultado r103 (053).** Com `5abb35f`, lock no quinto disparo nas
quatro unidades da PMU0. WrLvl e RxEn status zero. Valores finais
0200–023e abaixo da faixa E1. Ver AL1 em docs/questions.md. Confirmar
repetibilidade e validar PMU1 antes de declarar treinamento completo.

**Gate W:** nas quatro unidades, resposta diferenciada na Parte A
(um dbyte pode ficar perto de `0x2000`), lock B completo (`0x3` em ChA,
`0xc` em ChB) e RxEn com máscara `0xf` nos dois ranks, sem lock espúrio
no passo zero. Usar `0x0258..0x0280` de `E1` apenas como comparação.

### Fase C — RdDQS (Milestone M3, `0x100f`)

**Leitura:** [apêndice RDC](docsClean/appendix-wrlvl-rdc.md#aj2), `docsClean/07` (comparador,
burst de leitura, RdDQS 1D/2D), `logsRefs/037`–`042`.

1. **r104 (054)**. WrLvl repetiu o lock no quinto disparo. RDC de
   18 slots nos dois ranks, tags 372/376 e 373/377. Em 64 taps de 4e
   por rank, 28 esperas e 723 ticks, recepção e falhas 1ff em todos.
   Parada diagnóstica após R1. A1 dbyte 0 variou de 023e para 0200.
2. **r105 (055)**. Com 4e/4f fixos em 0035, a varredura interna
   0100–017f manteve recepção e falhas 1ff nos dois ranks.
   **r106 (056)**. Grade 16×16 por rank, 4e/4f juntos. Todas as
   36.864 leituras internas coincidiram. Nenhuma lane passou.
   **r107 (057)**. Conferir AL1 e verificar o padrão esperado e o estado
   do gerador no disparo. Comparar os contadores por lane com padrões
   controlados conforme docsClean/07 antes de ampliar a grade.
3. Revisar 1D (`Pattern = 4`/`7`, externo `4e/4f`, interno
   `0x01<d>f10..13`, ponto médio, média com `50/51`) e 2D (dois passes,
   `Pattern = 0`, VREF). Exigir falha sem janela, inclusive em RxEn.

**Gate C:** janelas válidas e margens positivas nos dois ranks, valores
`4e/4f` comparados com `~0x2f..0x4a`, duração do disparo explicada.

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
- [ ] Base do U-Boot, patches e fragmento registrados? IMEM e DMEM do SPL
      idênticas às do build independente da variante?
- [ ] `git -C docsClean status` limpo? Nenhum binário proprietário lido?
- [ ] Nenhum valor treinado de `E1` no firmware?
- [ ] CSRs via `csr_rd`/`csr_wr`; Message Block via `MB_*`?
- [ ] Antes de escrever na SRAM ACSM: escrita protegida e verificada
      (`acsm_write_verified()`/`acsm_load_gen()`)?
- [ ] Li o resultado de **todos** os dbytes antes do clear de `0x01f0bb`?
- [ ] Placa religada em FDL? `SERIAL_PORT` = FT232 por id?
- [ ] Run registrado em `logsRefs/NNN-*` + `README.md`; perguntas novas em
      `docs/questions.md`?
