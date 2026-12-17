<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Plano — Treinamento Independente de LPDDR5 (SpacemiT K3)

> **Público-alvo:** agente de IA executor. Siga as fases **na ordem**, sem pular
> gates, respeitando 100 % da Seção 1. docsClean em `e163c3e`. Leia `docsClean/`
> sob demanda (cada fase diz o quê). Revisado em 2026-12-17 após o
> [experimento 146](logsRefs/146-rdc-paired/readme.md). **Fase C em RdDQS 1D.**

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
   IMEM e DMEM. Última execução confirmada: **`r205`**. Transferência de `r92` sem confirmação.

### 1.3 CPU ARCv2/EM (RF16)
1. `make check && make test` antes de todo build de SPL.
2. Sem `r16`–`r25` (`-mrf16`); não mexa nas flags do `Makefile`; sem `-flto`.
3. CSRs só via `csr_rd`/`csr_wr` (16 bits); Message Block só via
   `MB_GET`/`mb_rd8`…; nunca `struct` sobre o Message Block.
4. Nada grande na pilha nem na DMEM (bursts grandes são gerados slot a slot,
   `acsm_load_gen()`); nunca zere `0x80000000`–`0x80002c63`.

### 1.4 Registro
- Todo run relevante: `build/bench/<ts>-rNN/` → `logsRefs/NNN-<nome>/`
  (próximo número livre: **`126`**) com `readme.md`, `inputs.sha256` e linha em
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
0200–023e abaixo da faixa E1. Ver AL1 em docsClean/appendix-wrlvl-rdc.md. Confirmar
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
   **r107 (057)**. Pattern 4 e candidatos lineares codificados conforme
   AL1. Nenhum ponto passou. d5 = 43/44 e 070062/64 = 007f (hex).
   **r108 (058)**. 070062/64 retornam 007f desde a escrita. Pulso
   0ac sem efeito em d0..5. DevInit d4=c9..cb, d5=43..44.
   **r109 (059)**. AM1 resolvida em 417841d. RDC 1D reserva o bit 7.
   USB confirmou stage e continue, mas a FT232 não recebeu saída em 65 s.
   **r110 (059)**. Mesmos hashes, USB OK, nenhuma linha em 65 s.
   **r111 (059)**. UART recuperada. Mesma imagem de r109. 384 pontos
   por rank, 55.296 leituras corretas, recepção e falha 1ff em todos.
   **r112 (060)**. Bordas separadas, 192 pontos por borda e rank.
   Nenhuma lane passou. Extremos b7/b8 iguais nas duas varreduras em
   32/36 lanes de R0 e 36/36 de R1.
   **r113 (061)**. A inversão do padrão esperado da lane 0 trocou
   as faixas de b7/b8 nos dbytes 0, 2 e 3 dos dois ranks. Dbyte 1
   inconclusivo perto de 512/512. Sem janela.
   **r114 (062)**. Na lane 0, padrões constantes sugerem zeros no
   dbyte 1 e ~75% de uns nos demais. bc varia com o padrão esperado.
   **r115 (063)**. Com PG e atrasos fixos, após solicitar c9/5a em
   MR33/34, b7 no dbyte 1 R0 lanes 0–7 passou de 512 para 296 e 256.
   Ficou em 256 após solicitar 36/a5 e durante R1. Sem leitura dos MRs.
   **r116 (064)**. MRW 36/a5 nos três pontos. Dbyte 1 lane 0 b7 = 520
   na primeira amostra e 512 nas outras 63. Sem queda para 256.
   **r117 (065)**. Dbyte 1 R0 lane 0 b7 caiu para 296 no disparo 8
   com c9/5a e para 256 no 9. Persistiu após 36/a5 em 16 e 24 e em R1.
   **Revisão AN1 (a05fd39)**. A queda acompanha o payload, mas
   512/512 → 256/768 não é a troca b7/b8 prevista. Os testes não
   demonstram programação correta por rank. A máscara lógica não pode
   ser inferida do campo CS de dois bits. Ver AN2 em docs/questions.md.
   **r118 (066)**. fb5 = 0001 → 2801 → 1401 → 0001 deu b7+b8 =
   2048 → 1024 → 1024 → 2048 em todas as lanes. Nenhum b7 zero.
   r114–117 já iniciavam com 1401. Não assumir o total da AN1.
   **r119 (067)**. Por borda, 20027 = 0f (MB) deu 1024 e 07 deu 512.
   Todos os 2304 pares confirmaram a escala. Nenhum b7 zero.
   **r120 (068)**. Vref fixo, atrasos por borda base+0..124 passo 4.
   4608 amostras com b7+b8 = 1024, b7 = 469–777. Sem janela.
   **r121 (069)**. Quatro Vrefs por borda e 16 atrasos. 9216 amostras
   completas, b7 = 469–777. Sem janela nos pontos medidos.
   **r122 (070)**. AN2 em 4a10326 substituiu a rotação proposta.
   Cinco MRW por rank, CS 1/2, slots 0–19, sem MR46. Pulso por Vref,
   próximo atraso antes de ler b7, limpeza dupla. 2048 disparos, 73728
   contagens completas. Nas lanes 0–7, mínimos de 510 na subida e 469
   na descida nos dois ranks. Sem janela. bc/bd não são critérios.
   **r123 (071)**. Controle inválido. Após escrita coletiva de zero em
   07f024..2b, 64/72 palavras PG não zeraram nos 24 disparos.
   **r124 (072)**. PG zerado nas 72 palavras em 24 disparos. Nenhuma
   lane de dados seguiu 0 → 2048 → 0. Dbyte 1 ficou em zero após o
   primeiro disparo e os demais em 1530–1542. Sem prova de recepção.
   **r125 (073)**. Inverter PG quase trocou b7/b8 nos dois ranks.
   Habilitadores 3/3/0/0. Sem inversão correspondente ao MRW.
   **r126 (074)**. Blocos ff → 00 → ff. Todos os 768 pares b7/b8 das
   lanes de dados idênticos aos de r125. Preâmbulo 36/a5 comum.
   **r127 (075)**. Preâmbulo RDC ff/ff e 00/00. Os 768 pares das
   lanes de dados repetiram r126 exatamente. RxEn inalterado.
   **r128 (076)**. AN3 c39a1bf. Broadcast 070f24..2b confirmado.
   bb zerou os 768 pares antes do RDC. Após disparo, iguais a r127.
   CSRs MRW conformes. Investigar captura do dbyte 1 e MRW nos demais.
   **r129 (077)**. Seis verificações de 152 palavras sem divergência.
   As 768 medições das lanes 0–7 repetiram r128. Lane 8 variou em 2 e 3.
   **r130 (078)**. 48 leituras estáveis, 20/21 = 0421/04e1/045f/0421.
   As 768 medições das lanes 0–7 repetiram r129.
   **r131 (079)**. Dbyte 1 RxEn 04e1 → 04a1 → 04e1 nos dois ranks.
   Os 768 pares das lanes de dados repetiram r130.
   **AN4 (cf99c71)**. A referência usa NOP 7b00/0400 (r=15)
   após cada MRW nos slots 0–19. O gerador e o teste de r129 ainda
   concordavam com a especificação antiga (2b00/0000). A releitura da
   SRAM valida a gravação, não o intervalo. Não substituir outros NOPs
   indiscriminadamente. Em r130, 20/21 = 0421/04e1/045f/0421 em ambos
   os ranks. Dispersão 0xc0 contra 0x24–0x2c na PMU0. A conversão de
   aa segue docsClean/07. Investigar o rastreamento anterior ao commit.
   **r132 (080)**. AN4 aplicada aos cinco MRWs de preparação RDC.
   Seis verificações da SRAM passaram. Os 768 pares repetiram r130.
   **r133 (081)**. Dbyte 1 em ambos os ranks. aa = 001f após 97
   bursts, 0400 na entrada da fase 2, 4800 no passo 18, 5421 na fase 3.
   R1 dbyte 0 mudou para 045d. Os 768 pares RDC repetiram r132.
   **r134 (082)**. Todos iniciam em 0800. Dbyte 1 nos dois ranks
   passa a 001f durante os 97 bursts, depois 003f e 0400.
   **r135 (083)**. 1 + 96 bursts. Dbytes 1 e 2 em 043f após 1,
   depois 001f e 0c1d nos dois ranks. Os 768 pares RDC repetiram r134.
   **r136 (084)**. 32 + 65. D1/D2 em 0420/081e após 32 nos dois
   ranks, separados por 62 passos finos. Os 768 pares RDC repetiram r135.
   **r137 (085)**. 2 + 95. D1/D2 em 043e/0800 após 2 nos dois
   ranks. Os 768 pares RDC repetiram r136.
   **r138 (086)**. AN5 com CS 3, 97 bursts contínuos. D1 entrou na
   fase 2 com 0400, 18 passes nos dois ranks. RDC idêntico a r134.
   **r139 (087)**. AN6 A0/B0/A1/B1 com seleção confirmada. Fase 2
   em 18 passes no A e 15 no B. Os 768 pares RDC repetiram r138.
   **r140 (088)**. 16 leituras iguais, 2002a/37/41 = 1/041c/1 e
   a7/b1/b9/ba = 0200/0182/1/1. RDC repetiu r139.
   **r141 (089)**. b9/ba antes da carga. A 18 passes, B 15. RxEn
   e os 768 pares RDC repetiram r140.
   **AN7 (d24f7f6)**. Seletores e leituras de r139–141 compatíveis.
   A referência mantém 2002a = 1 durante todo o RxEn. O acesso host
   0d0000 citado na resposta é distinto da sequência da PMU (AN8).
   r142 isola apenas a carga da fase 1. Os dois MRWs e a fase 2 ainda
   zeram 2002a temporariamente. Conferir tag 3e0 antes de interpretar
   os resultados, pois uma divergência ativa a recarga pelo método 020.
   **r142 (090)**. Quatro cargas diretas da fase 1 sem divergência
   ou recarga. RxEn e os 768 pares RDC repetiram r141.
   **r143 (091)**. 16 cargas diretas, 1632 palavras conferidas sem
   recarga. RxEn e os 768 pares RDC repetiram r142.
   **r144 (092)**. Sem logs de sucesso durante as cargas. RxEn e os
   768 pares RDC repetiram r143.
   **r145 (093)**. aa inicial 0820 aumentou a dispersão de 192 para
   256 passos nos dois ranks. Os 768 pares RDC repetiram r144.
   **r146 (094)**. D1 lane 0 b7/b8 = 0/776 e depois 8/776 nos
   dois ranks. RDC repetiu r144.
   **AN8 (7a4211e)**. Acesso direto confirmado. Sem prazo máximo entre
   carga e disparo. Manter o mínimo de 6 clocks DFI após 20027. Na fase
   1, aa segue RDQS_t diretamente. b7/b8 não alimentam o detector.
   **r147 (095)**. D1/D2 iguais após 2, distintos após 8. A divisão
   mudou o resultado final. D2 R1 travou no índice 8 e gravou 02d5.
   **r148 (096)**. 97 contínuos, conclusão em 14/18/15/14 nos dois
   ranks sem contagens incompletas. D2 R1 não repetiu o passo 9.
   **r149 (097)**. 65 bursts contínuos. D1 em 003f com b7/b8 = 0/520
   nos dois ranks. Os 768 pares RDC repetiram r148.
   **r150 (098)**. AN9 aplicada. Quatro fechamentos em 3 polls,
   RDC igual a r148. a3, 0f, 00 e 57 diferem da AN9. Ver AN10.
   **r151 (099)**. DevInit altera a3 de 0b33/0b3f para 0000/000c
   e 0f de 1086 para 1006. 00/57 já entram em 0006/0000. RDC igual a r150.
   **r152 (100)**. a3 original apenas durante RxEn, confirmado em 3e6.
   Mesmos commits e 768 pares RDC de r151. Sem janela.
   **r153 (101)**. 0f de entrada (1086) somente durante RxEn. Retorno
   a 1006 antes do RdDQS. Commits e 768 pares RDC iguais a r151.
   **r154 (102)**. a3 e 0f de entrada juntos durante RxEn. Registros
   380/381 e 768 pares RDC iguais em r151–r154.
   **r155** cancelado. AN10 confirma os CSRs de r151 durante RxEn e RdDQS.
   **r156 (103)**. Máscaras 2801/1401, 768 pares com total 1024.
   Sem resposta consistente a MR33/34. Quatro fechamentos concluídos.
   **r157 (104)**. Pattern 4, 65536 contagens válidas. Mínimos 510/512/510/510
   na subida e 469/504/469/469 na descida nos dois ranks e quatro Vrefs.
   **r158 (105)**. 65536 atrasos e 512 Vrefs conferidos. Mínimos iguais a r157.
   **r159 (106)**. De -192 a +192 em passos de 32, 212992 pares válidos,
   nenhum ponto sem erros. Gates restaurados. Mínimo global de 469.
   **AN11 (9b95051)**. PMU0 tem 15 passos por unidade na referência.
   Inativos em 0800. Não impor a contagem à PMU1.
   **AN12 (9df7228)**. Conversão inicial e LPCA aplicadas. Ver AN13 abaixo.
   **Bancada**. Consultar AN26 e AN27 para a leitura FIFO,
   fontes e imagens em `build/rNNN-src/` e hashes próprios. Um FDL por teste.
   **r160 (107)**. WrLvl 0200/01d8/01ea/020a nos dois ranks. RxEn
   0421/04a1/0423/0421, A/B 17/14 passos. Sem janela nos 13 offsets.
   **r161 (108)**. Inativos em 0800. Burst extra incrementa D0/D2/D3 e
   decrementa D1 nos dois ranks. RxEn ativo igual a r160. Sem janela.
   **r162 (109)**. 760/768 pares iguais a r156. Só mudou D1 R0 no primeiro
   disparo. Nenhum acompanhamento de MR33/34 após a correção do WrLvl.
   **r163 (110)**. Inversão de sentido nos oito pares com sementes explícitas.
   Após restaurar aa, os 768 pares RDC repetiram r162.
   **r165 (111)**. Base r162. MR12 lento em quatro unidades, 10 polls.
   RxEn inalterado e 768 pares iguais a r162. r164 não executado.
   **r166 (112)**. 97 disparos individuais. Fase 1 a até seis passos da AN11,
   fase 2 em 15 passos nas quatro unidades. Fase 3 contínua, RDC igual a r165.
   **r167 (113)**. Fase 3 em 65 disparos individuais. Oito valores RxEn
   dentro da AN4 na PMU0, dispersão 40/42. RDC idêntico ao r166.
   **r168 (114)**. Disparos separados no RDC, 768 pares iguais a r167.
   D1 R0 em 0475, dois passos abaixo da AN4. Dispersão 38/40.
   **r169 (115)**. RxEn dentro da AN4. Nenhum ponto sem erros em 65536
   medições. Mínimos iguais a r158.
   **r170 (116)**. Quatro cargas diretas sem divergência. Sem janela.
   **r171 (117)**. Dez MRWs separados concluídos em um poll cada. Sem janela.
   **AN13 (4b7ad7e)**. r172 preservado sem execução.
   **r173 (118)**. Falha no flush direto 6.1 antes de liberar MemResetL.
   **r174 (119)**. Flush 6.1 e 480 concluídos. 481 A0 com 18 divergências
   em 32 palavras antes do disparo MR28.
   **r175 (120)**. Releitura após escrita completa. 23 disparos sem divergências.
   RxEn 15 passos nas quatro unidades. Sem janela em 65536 medições.
   **r176 (121)**. Quatro blocos por canal e rank, restauração confirmada.
   Nenhum ponto sem erro em 65536 medições.
   **r177 (122)**. 768 pares idênticos a r168 após AN13.
   **r178**. Variante em baixa velocidade preservada sem execução.
   **r179 (123)**. b9/ba=1/1 e 70060/65=0085/01ff confirmados. Os 768
   pares repetiram r177. Sem inversão por MR33/34.
   **r180 (124)**. b9/ba=1/1 nos quatro dbytes. 65536 pontos válidos sem
   janela. Mínimos 510/512/510/510 e 469/504/469/469 em todas as linhas.
   **r181** preservado sem execução. Transferência r182 falhou.
   **r183 (125)**. AN14–16. 24 disparos concluídos, sem divergência na SRAM.
   Espera FSP provisória de 4 µs. Mínimos iguais a r180.
   **r184** preservado sem execução.
   **r185 (126)**. AN17. RxEn passou nas oito unidades de dbyte/rank.
   R0 subida sem janela nos 32 bits, mínimos 510/512/510/510. SPL -110.
   **r186 (127)**. AN20 implementada e simulada. SPL 0x100f repetiu
   a falha de r185 na subida R0. Não habilita os bits opcionais 7, 8 e 10.
   **r187 (128)**. 020015=0 antes do RDC. AN22 confirmou o valor. Sem janela R0.
   **r188 (129)**. MR1=b0, MR10=58, MR20=02. Cálculo e leituras de 020015 iguais a zero. Sem janela.
   **r189 (130)**. Os 768 pares repetiram r177. Só a inversão do PG teve efeito reproduzível. Ver AN23.
   **r190 (131)**. FIFO primária zerada inclusive MR5 e MR8. Ponteiros 63 após congelamento.
   **r191 (132)**. Ambos os bancos com 70/71=fc00 e 73/74=0000 antes do MRR, após done e após congelamento. Ver AN24.
   **r192 (133)**. AN24 habilitou a captura nos dois bancos. Ponteiros 63→12 no MRR e 12→4 no RDC. Dados invariantes por MR. Ver AN25.
   **r193 (134)**. Nenhuma das 64 posições dos dois bancos respondeu à inversão de MR33 ou MR34. Decodificação pendente em AN25.
   **r194 (135)**. AN25 com WCK e MRR no slot 10. Ponteiro 28. Banco primário varia, secundário invariável. Repetir e inverter a ordem de MR5 e MR8 para verificar dados residuais.
   **r195 (136)**. D0/D2 primários nos dois ranks seguem o MR atual em 32 e o anterior em 16. Repetir MR33 e MR34 após cada escrita e comparar 16/24/32.
   **r196 (137)**. Repetições de MR33/34 zeradas no primário. Posição 32 instável em R1 D0. AN1 e AN23 divergem sobre leitura. Comparar RDC direto após cada polaridade.
   **r197 (138)**. RDC com reset por lançamento, primário zerado nos quatro padrões testados (00, ff, 00, Pattern 4). Comparar com e sem pulso mantendo 1f00a constante.
   **r198 (139)**. Sem pulso, ponteiro 28→20 e sem resposta à polaridade. Pattern 4 deu aa apenas em D1 posição 7 nos dois ranks. Comparar 1f00a baixo e alto durante RDC com reset idêntico.
   **r199 (140)**. AN26 confirma IDs e MR33/34 somente escrita. 1f00a alto em RDC reproduziu os 4096 bytes primários de r198. Ler MR16/MR20 e validar escrita reversível via MRR.
   **r200 (141)**. MR16 repetido em 45. MR20 em 44 no R0 D0 e 00 nos demais após Pattern 4. RDC idêntico ao r199. Intercalar MR8/16/20 e verificar AN27.
   **r201 (142)**. Primeiro zero após RDC passou de MR16 para MR8. MR16 em 45 nas 24 amostras. MR20 sem 02. Repetir MR8 imediatamente após RDC e conferir AN27.
   **r202 (143)**. MR8 após RDC em 00 e depois 19 nos dois ranks. MR20 sem 02. Comparar com espera equivalente sem leitura extra. AN27 pendente.
   **r203 (144)**. AN27 confirma MR20 somente escrita e primeira leitura descartável. MR14 em 28→29→28 nos dois canais e ranks a 6400 MT/s. RDC igual a r202. Comparar MRWs isolados com o lote de cinco.
   **r204 (145)**. Cinco MRWs separados por 1 µs reproduziram os 4096 bytes primários da r203. Comparar FIFO e b7/b8 no mesmo rank e padrão com os controles da AN27.
   **r205 (146)**. FIFO igual à r204. Pattern 4 altera b7/b8 só nas lanes ímpares de D1 nos dois ranks. Fixar MR33/34 e variar apenas a inversão de MR31/32.
   Manter bordas separadas (AN2) e parada após 1D até validar as janelas.
   Não validar treino com padrões constantes.
   Quando houver janela, preservar a subida treinada ao treinar a descida.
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
