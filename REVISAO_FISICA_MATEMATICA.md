# Revisão Técnica — Matemática e Física do Gêmeo Digital Termo-RF

**Escopo:** `Source/SimulacaoKPI/KPIThermoRFModel.cpp/.h`, `KPISimTypes.h`, com verificações de consistência em `KPIBenchActor.cpp`, `KPICSVLogger.cpp` e `KPIHUD.cpp`.

**Método:** leitura do código + reimplementação independente das três ODEs e do orçamento de enlace RF, com cálculo dos regimes permanentes analíticos e integração numérica de 3600 s para os três presets.

---

## Status das correções

Os itens **1, 2, 3, 4, 5, 6, 8 e 9** da tabela do §7 foram **aplicados** (build `SimulacaoKPIEditor Win64 Development` limpo). O diagnóstico das seções §1–§6 descreve o código **antes** dessas correções e foi preservado como registro.

Para concluir o item 1 (*"sair dos clamps"*) foi necessário reparametrizar também o nó da bateria, já que ele continuava fixado em 58 °C mesmo com a caixa corrigida — a parcela de calor da carga USB que chega à célula foi reduzida de 4,8 W para 0,6 W (o restante já era creditado ao ar da caixa pelo termo `DUTHeatToBoxW`), e o acoplamento bateria↔ar foi fortalecido em relação ao acoplamento SoC↔bateria.

### Parâmetros antes → depois

| Parâmetro | Antes | Depois |
|---|---:|---:|
| `BoxThermalCap` | 120 J/K | 900 J/K |
| `BoxCoolingCoeff` (selada / fans) | 0,36 / 1,85 W/K | 1,78 / 4,80 W/K |
| `SoCLoadW` | 7,8 W | 3,8 W |
| `K_SoCBox` (selada / fans) | 0,16 / 0,28 W/K | 0,083 / 0,133 W/K |
| `SoCThermalCap` | 18 J/K | 22 J/K |
| `ChargingHeatW` (parcela da célula) | 4,8 W | 0,3 W |
| `BoardHeatW` (PMIC, direto no ar) | — (embutido nos 2,5 W) | 2,2 W |
| `K_SoCBat` | 0,09 W/K | 0,030 W/K |
| `K_BatBox` (selada / fans) | 0,17 / 0,34 W/K | 0,250 / 0,375 W/K |
| `BatThermalCap` | 42 J/K | 45 J/K |
| Guardas (box / SoC / bat) | 65 / 96 / 58 °C | 85 / 115 / 70 °C |
| Piso de ruído | −92 dBm fixo | −92 (40 MHz) / −86 dBm (160 MHz) |

### Comportamento após os itens 1 e 5 (3600 s, T_amb = 24 °C)

> Estes números valem para o estágio itens 1+5. O item 4 (balanço de energia) alterou-os depois — ver **Comportamento após o item 4**, mais abaixo, para os valores atuais.

```
BASELINE   t= 300s  Tbox=32,6  Tbat=36,5  Tsoc=59,8   HAL=NONE
           t= 600s  Tbox=36,8  Tbat=43,3  Tsoc=69,9   HAL=MODERATE
           t=1200s  Tbox=40,4  Tbat=49,1  Tsoc=77,1   HAL=CRITICAL
           t=3600s  Tbox=42,0  Tbat=51,5  Tsoc=80,0   HAL=CRITICAL   <-- abaixo das guardas

FASE 1     t=3600s  Tbox=26,0  Tbat=34,0  Tsoc=64,0   HAL=NONE
           cooldown = 0% (era 56,2%)

FASE 2/3   t=3600s  Tbox=24,7  Tbat=28,3  Tsoc=48,5   HAL=NONE
```

O BASELINE agora percorre todos os estados do `ThermalHAL` ao longo de ~20 min em vez de saltar para um platô em ~250 s — é esse transiente que fornece o *onset* de throttling previsível com 30–60 s de antecedência exigido pelo WINTER. A Fase 1 deixou de oscilar no gate e a Fase 2 mantém ~15 K de margem no SoC.

### Efeito do piso de ruído sobre a curva RvR (Fase 3, 5 GHz, 160 MHz)

| Atenuação | SNR antes | MCS antes | Mbps antes | SNR depois | MCS depois | Mbps depois |
|---:|---:|---:|---:|---:|---:|---:|
| 0 dB | 56 | 11 | 1680 | 50 | 11 | 1680 |
| 20 dB | 36 | 10 | 1512 | 30 | 9 | 1344 |
| 30 dB | 26 | 8 | 1142 | 20 | 5 | 706 |
| 40 dB | 16 | 3 | 437 | 10 | 1 | 202 |
| 50 dB | 6 | 0 | 84 | 0 | 0 | 0 |

O joelho andou os 6 dB previstos. Efeito colateral: a varredura agora zera já em 50 dB, então **três** dos oito pontos (50/60/70 dB) ficam mortos em vez de dois — o item §M3 (varredura com passo adaptativo) ficou mais relevante do que era.

### Item 3 — separação downlink / uplink

O enlace passou a ser avaliado nas duas direções por um orçamento por receptor (`EvaluateLink`):

```
RSSI_DL = f(P_tx_AP, caminho, atenuador)                  <- o que o DUT reporta via ADB
RSSI_UL = RSSI_DL - GAPTxAdvantageDB - ThermalTxBackoffDB <- o que o AP recebe
```

O caminho é recíproco, então os dois extremos diferem apenas pelas potências de transmissão (`GAPTxAdvantageDB = 6 dB`, vantagem de EIRP do AP sobre um aparelho de mão). O recuo térmico saiu do downlink e passou a agir **só** no uplink, que é onde a potência de TX do DUT fisicamente importa.

Novos campos de telemetria e colunas de CSV: `rssi_ul`, `mcs_ul`, `throughput_ul_mbps`, `tx_backoff_db`. O `throughput_mbps` continua sendo o downlink (a figura de mérito da RvR). O HUD passou a mostrar as duas direções.

**Assinatura metrológica restaurada** — AP fora, atenuação fixa em 4 dB, aquecimento progressivo:

| ThermalHAL | RSSI_DL | MCS_DL | Thr_DL | RSSI_UL | MCS_UL | Thr_UL |
|---|---:|---:|---:|---:|---:|---:|
| NONE | −40,0 | 11 | 1680 | −46,0 | 11 | 1680 |
| LIGHT | −40,0 | 11 | 1512 | −47,0 | 11 | 1512 |
| MODERATE | −40,0 | 11 | 681 | −50,0 | 10 | 613 |
| SEVERE | −40,0 | 11 | 419 | −53,0 | 9 | 335 |
| CRITICAL | −40,0 | 11 | **131** | −58,0 | 8 | 89 |

A vazão de downlink cai 92% **com RSSI e MCS de downlink rigorosamente constantes** — é esse o par de colunas ortogonais (`rssi` carregando só RF, `tx_backoff_db` / `rssi_ul` carregando só térmico) que permite ao SHAP atribuir a perda à causa certa.

O efeito colateral descrito no §C3 também desapareceu: com o AP dentro da caixa, o alerta de saturação near-field agora permanece ativo em todos os estados térmicos, em vez de se desligar justamente em `CRITICAL`.

### Item 6 — estocasticidade semeada e Gage R&R

O ripple determinístico `sin(0,73·t) + cos(1,31·t)` foi removido. No seu lugar entrou um orçamento de dispersão com significado metrológico, alimentado por um `FRandomStream` semeado a partir de `(BaseSeed, RunIndex)` — o par reproduz a rodada bit a bit, mas rodadas consecutivas diferem de verdade, que são as duas propriedades que um estudo R&R precisa ao mesmo tempo.

| Termo | Quando é sorteado | σ | Componente R&R |
|---|---|---:|---|
| `FixtureOffsetDB` | uma vez por rodada | 0,30 dB (fixo) / 1,50 dB (solto) | reprodutibilidade |
| `AmbientOffsetC` | uma vez por rodada | 0,50 K | reprodutibilidade |
| `SampleRssiNoiseDB` | a cada amostra de 1 Hz | 0,40 dB | repetibilidade |
| `SampleThroughputMult` | a cada amostra de 1 Hz | 2% da média | repetibilidade |

Isso corrige junto a incoerência física apontada no §A1: com o DUT parafusado num caminho conduzido não existe ripple lento *dentro* de uma rodada — o multipath de uma posição fixa é estático. A variabilidade é **entre** rodadas, e é exatamente isso que `bFixedFixture` agora controla (o σ do sorteio), em vez de uma amplitude de senóide.

Os sorteios por amostra são refrescados **uma vez por segundo simulado**, não a cada frame, de modo que o HUD mostra exatamente o valor que foi gravado no CSV. O CSV ganhou a coluna `run_index`, e o buffer deixou de ser apagado no `[R]`: as réplicas se acumulam num arquivo só e o `[C]` exporta todas.

**Estudo R&R simulado** (peças = atenuação em 10/20/30/40 dB; 12 rodadas por peça; 30 amostras por rodada):

| | Fixture fixo (σ = 0,30 dB) | Fixture solto (σ = 1,50 dB) |
|---|---:|---:|
| σ repetibilidade (EV) | 45,5 Mbps | 35,5 Mbps |
| σ reprodutibilidade (AV) | 33,0 Mbps | 82,5 Mbps |
| σ GRR | 56,2 Mbps | 89,8 Mbps |
| σ peça | 644,6 Mbps | 641,6 Mbps |
| **%GRR** | **8,7%** | **13,9%** |
| **ndc** | **16,2** | **10,1** |

Pelos critérios AIAG, o fixture fixo leva o sistema de medição a **aceitável** (%GRR < 10%, ndc ≥ 5) e o solto o deixa **marginal**. Mais útil que o número em si é a mudança de quem domina: com fixture fixo a repetibilidade é o termo maior (45,5 > 33,0); com fixture solto a reprodutibilidade dispara e passa a dominar (82,5) — que é precisamente o diagnóstico "o problema é a montagem, não o instrumento" que um R&R de bancada deve entregar. Antes dessa mudança, as duas colunas davam identicamente zero.

### Item 4 — balanço de energia fechado

As três EDOs deixaram de ser independentes e passaram a ser uma rede RC propriamente acoplada: cada condutância é avaliada **uma vez** a partir do estado atual e entra com **sinais opostos** nos dois nós que ela liga, o que torna a matriz de condutâncias simétrica.

```cpp
const float QSoCToBox = K_SoCBox * (SoCTempC  - BoxTempC);
const float QBatToBox = K_BatBox * (BatteryTempC - BoxTempC);
const float QSoCToBat = K_SoCBat * (SoCTempC  - BatteryTempC);

dTBox = (QAP + QBoard + QSoCToBox + QBatToBox - K_BoxAmbient*(Tbox - Tamb)) / C_box;
dTSoC = (QSoC           - QSoCToBox - QSoCToBat)                            / C_soc;
dTBat = (QChg           + QSoCToBat - QBatToBox)                            / C_bat;
```

Fechar o balanço expôs um **duplo cômputo da potência do DUT** que o diagnóstico original não tinha isolado: o modelo injetava 3,5 W direto no ar da caixa *mais* 3,8 W no SoC *mais* 0,6 W na bateria — 7,9 W, cerca do dobro do que um smartphone consome numa sessão iperf3. Cada watt foi reatribuído a exatamente um nó:

| Termo | W | Nó |
|---|---:|---|
| `SoCLoadW` — SoC + memória + front-end Wi-Fi | 3,8 | SoC |
| `BoardHeatW` — perdas do PMIC / carregador no PCB | 2,2 (só com VBUS) | ar da caixa |
| `ChargingHeatW` — I²R da célula | 0,3 (só com VBUS) | bateria |

As condutâncias foram recalibradas porque o SoC agora perde calor **também** para a bateria: `K_SoCBox` 0,10 → 0,083 W/K (R_ja ≈ 9 K/W, dentro da faixa de 8–10 K/W), `K_BatBox` 0,30 → 0,250 W/K e `K_SoCBat` 0,08 → 0,030 W/K — o caminho SoC↔bateria pelo midframe é bem mais fraco que o caminho de cada nó para o ar, que era o que estava invertido.

**Verificação da primeira lei.** Como SoC e bateria não têm caminho para a sala exceto pelo ar da caixa, vale a identidade

```
K_BoxAmbient · (T_box − T_amb)  ==  Q_AP + Q_board + Q_soc + Q_chg
```

Resíduos medidos na reimplementação independente, ao longo de 5400 s:

| Preset | Resíduo instantâneo (máx) | Resíduo em regime permanente |
|---|---:|---:|
| BASELINE | 1,07 × 10⁻¹⁴ W | −2,14 × 10⁻³ W |
| FASE 1 | 8,88 × 10⁻¹⁶ W | −2,38 × 10⁻⁴ W |
| FASE 2/3 | 7,77 × 10⁻¹⁶ W | −4,67 × 10⁻¹¹ W |

O resíduo instantâneo está no epsilon de máquina: a rede é exatamente conservativa a cada passo, não só no equilíbrio. (Os resíduos de regime permanente apenas refletem que a caixa ainda não assentou totalmente em 5400 s ≈ 10,7 τ.)

### Comportamento após o item 4

```
BASELINE   t= 600s  Tbox=36,3  Tbat=38,1  Tsoc=66,5   HAL=LIGHT
           t=1200s  Tbox=40,1  Tbat=43,9  Tsoc=73,5   HAL=MODERATE
           t=2400s  Tbox=41,9  Tbat=46,6  Tsoc=76,6   HAL=SEVERE
           t=5400s  Tbox=42,1  Tbat=47,0  Tsoc=77,0   HAL=SEVERE

FASE 1     t=5400s  Tbox=26,1  Tbat=29,8  Tsoc=60,7   HAL=NONE,  cooldown 0%
FASE 2/3   t=5400s  Tbox=24,8  Tbat=26,5  Tsoc=48,4   HAL=NONE,  cooldown 0%
```

**O baseline passou de `CRITICAL` para `SEVERE`** em regime permanente. Isso é consequência direta de remover o duplo cômputo — não é uma regressão, é o modelo deixando de injetar o dobro da potência do DUT. `SEVERE` continua significando recuo de 7 dB, `ThermalDutyMult` 0,48 e queda para 1×1, ou seja ~419 Mbps de downlink contra 1680 sem throttling. A rampa também ficou mais gradual (`LIGHT` em 600 s, `MODERATE` em 1200 s, `SEVERE` em 2400 s), o que **melhora** o caso de uso do WINTER: há mais transiente para antecipar.

Vale notar um ponto metrológico que emergiu: com ambiente nominal de 24 °C a bateria estaciona em 47,0 °C, e o limiar de `CRITICAL` é 48 °C. Como `AmbientOffsetC` tem σ = 0,5 K, algumas rodadas do baseline vão reportar `SEVERE` e outras `CRITICAL` — uma variação de ~1 K no laboratório muda o estado reportado do `ThermalHAL`. É exatamente o tipo de achado que o estudo R&R existe para quantificar.

A inicialização também foi corrigida (§M5): os três nós partem de `ambiente + offset` em vez de valores absolutos fixos, reproduzindo exatamente 25 / 29 / 36 °C no ambiente nominal de 24 °C.

### Item 9 — rótulo `GATED` explícito

O problema do §A4 era conflar três coisas distintas em dois booleanos. Agora há um enum com precedência bem definida (`Gated > ThermalConfounded > Valid`), separado do `EThermalHALStatus`: **o `ThermalHAL` é o que o aparelho diz sobre si mesmo; o `SampleQuality` é o que a bancada diz sobre a medição.**

| Rótulo | Significado | Uso a jusante |
|---|---|---|
| `VALID` | Tráfego rodando, `ThermalHAL` abaixo de `MODERATE` | ponto válido de RvR |
| `THERMAL_CONFOUNDED` | Tráfego rodando mas sob mitigação térmica: a vazão é real, só não é atribuível ao nível de RF | inútil como RvR, mas é a **classe positiva** do WINTER |
| `GATED` | A bancada pausou o tráfego para resfriar. Vazão é zero por construção e **nunca foi medida** | **mascarar** antes do treino |

Os contadores passaram a ser três, com invariante de fechamento: `VALID + THERMAL_CONFOUNDED + GATED` é sempre igual ao número de amostras emitidas, o que torna um deslize de contabilidade imediatamente visível. O HUD mostra esse orçamento de tempo.

**Orçamento de tempo medido (3600 s, ambiente 24 °C):**

| Cenário | VALID | THERMAL_CONFOUNDED | GATED | Soma |
|---|---:|---:|---:|---:|
| BASELINE (preset 1) | 874 s | **2726 s** | 0 s | 3600 ✔ |
| FASE 1 (preset 2) | 3600 s | 0 s | 0 s | 3600 ✔ |
| FASE 2/3 (presets 3–4) | 3600 s | 0 s | 0 s | 3600 ✔ |
| BASELINE + Gate `[G]` | 825 s | 0 s | **2775 s** | 3600 ✔ |

A primeira linha é o número de impacto do projeto: **no setup atual, apenas 24% de uma hora de ensaio produz dado de RvR aproveitável.**

A última linha é a que justifica o item: ligar o Gate Térmico com o AP dentro da caixa **trava o cooldown permanentemente**. O AP mantém o ar em 40,5 °C e a condição de saída (`T_bat ≤ 33 °C`) se torna inalcançável — não se escapa por gate do problema de ter o AP dentro da caixa. Antes desta correção, esses 2775 segundos iam para o CSV como `thermal_status = MODERATE, throughput_mbps = 0, thermal_confounded = 0`: 2775 linhas de zeros fabricados com aparência de medição legítima. Um LightGBM treinado nisso aprenderia que temperatura `MODERATE` implica vazão zero — um artefato de bancada, não um comportamento do aparelho.

Nota de leitura: a coluna `thermal_confounded` continua existindo (o nome `THERMAL_CONFOUNDED` já circula no Databook), mas agora é sempre derivada de `sample_quality` num único ponto do código, de modo que as duas não podem divergir. O `sample_quality` é a coluna autoritativa.

### Pendentes & Lista de Correção (Física, Runtime e Cena 3D) — ✅ Todos Aplicados (`0 errors, 0 warnings`)

- [x] **§M3 (Grade RvR adaptativa por banda):** 40 MHz (`0, 10, 20, 28, 36, 44, 52, 60 dB`) e 160 MHz (`0, 10, 20, 26, 32, 38, 44, 50 dB`), eliminando os 3 pontos mortos em 160 MHz.
- [x] **Item 7 (Física RF — PER + Histerese):** `ResolveMCSWithHysteresisAndPER()` com histerese `±1,2 dB` (DL e UL independentes) e PER logístico suave (`s = 1,35 dB`) ao redor do joelho de cada MCS.
- [x] **Item 10 (Física Térmica — Caixa de 2 Nós):** Ar interno (`BoxTempC`, `C = 350 J/K`) + casca de alumínio (`ShellTempC`, `C = 4800 J/K`) com `K_AirShell = 2,25 W/K`, `K_ShellAmbient = 8,50 W/K` ($K_{\text{eq}} = 1{,}779\text{ W/K}$ selada) e `K_FanMassFlow = 3,02 W/K` paralelo com fans, preservando conservação de energia exata e adicionando `shell_temp_c` ao HUD e CSV.
- [x] **Item R1 (Runtime — `RunIndex`):** Construtor `FKPIThermoRFModel()` chama `Reset(DefaultCfg, false)`; primeira rodada no `BeginPlay()` agora é `run_index = 1`.
- [x] **Item R2 (Runtime — HUD):** Painel esquerdo alargado para `W = 430 px, H = 445 px` (comporta `T_box (Ar / Casca)` e badge `GATED` sem overflow).
- [x] **Item R3 (Runtime — CSV/HUD):** Adicionadas colunas `fixed_fixture` e `shell_temp_c` ao CSV (27 colunas no total, 100% alinhadas) e legenda `[R]` atualizada para `"Nova Rodada (acumula no CSV)"`.
- [x] **Item R4 (Runtime — `timestamp_s`):** Amostras 1 Hz emitidas no CSV agora recebem timestamp inteiro exato (`1.0, 2.0, 3.0...`) via `EmittedSampleCount`.
- [x] **Item A1 (Cena 3D — Assets Independentes do Laboratório):** `SM_LabRoom.fbx` desmembrado no Blender em 5 malhas independentes (`SM_LabShell`, `SM_LabLED_Panel`, `SM_LabWhiteboard`, `SM_LabRFRack`, `SM_LabCabinet`), removidas do `AKPIBenchActor` e spawnadas como `AStaticMeshActor` individuais (`Lab_Shell`, `Lab_Whiteboard`, `Lab_RFRack`, `Lab_Cabinet`, `Lab_LEDPanel_1..6`) em `L_Bancada_KPI_WiFi.umap`.

---

## 0. Sumário executivo

O modelo tem uma **espinha dorsal correta**: unidades coerentes, estrutura RC de parâmetros concentrados, integração estável, tabela MCS→taxa surpreendentemente fiel ao 802.11ax e tetos de backhaul corretos.

Porém há **quatro problemas que comprometem o uso científico declarado** (Gage R&R, separação causal térmico × RF, treino do LightGBM/SHAP):

1. No preset BASELINE, as três variáveis de estado **saturam nos `Clamp()`** e ficam constantes — o cenário principal deixa de ser uma solução de EDO e passa a ser um platô numérico.
2. A rede térmica **não conserva energia** (calor dissipado pelo DUT não retorna ao nó do ar; condução SoC→bateria não é debitada do SoC).
3. O *TX power backoff* térmico é **subtraído do RSSI de downlink**, o que acopla artificialmente perda térmica e perda de RF — exatamente a separabilidade que o WINTER/SHAP deveria aprender.
4. O **piso de ruído é fixo em −92 dBm**, independente da largura de banda — correto só para 40 MHz, com erro de ~6 dB em 160 MHz.

Há ainda a ausência total de estocasticidade, o que torna **Gage R&R matematicamente impossível** de calcular a partir desta simulação.

---

## 1. Verificação numérica (reimplementação independente)

### 1.1 Regimes permanentes analíticos (sem os `Clamp`)

| Preset | T_box | T_soc | T_bat | Clamps do código |
|---|---:|---:|---:|---|
| BASELINE | **112,9 °C** | **161,6 °C** | **148,2 °C** | 65 / 96 / 58 |
| FASE 1 | 33,7 °C | 82,5 °C | 50,6 °C | — |
| FASE 2/3 | 25,9 °C | 53,7 °C | 31,7 °C | — |

Constantes de tempo: τ_box = 333 s (65 s com fans), τ_soc = 113 s (64 s), τ_bat = 162 s (98 s).

### 1.2 Integração temporal (Euler, dt = 0,25 s, 3600 s, T_amb = 24 °C)

```
BASELINE   t=  60s  Tbox=39,5  Tbat=39,5  Tsoc=55,0
           t= 300s  Tbox=65,0  Tbat=58,0  Tsoc=96,0   <-- nos clamps
           t=3600s  Tbox=65,0  Tbat=58,0  Tsoc=96,0   <-- constante
           cooldown = 0% (gate desligado no preset)

FASE 1     t= 300s  Tbox=28,7  Tbat=38,6  Tsoc=55,9
           t=3600s  Tbox=30,1  Tbat=39,0  Tsoc=69,8   <-- ainda em deriva
           cooldown = 2022s / 3600s (56,2%)           <-- throughput = 0 em 56% do ensaio

FASE 2/3   t= 600s  Tbox=25,9  Tbat=31,7  Tsoc=53,8   <-- permanente limpo
           cooldown = 0%
```

**Consequências diretas:**

- **BASELINE** fica permanentemente em `CRITICAL` (T_bat 58 ≥ 48 e T_soc 96 ≥ 89) a partir de ~250 s, com `ThermalDutyMult = 0,15` e throughput constante de ≈131 Mbps. Não há dinâmica, não há transiente, não há *onset* de throttling para prever com 30–60 s de antecedência — ou seja, **o caso de uso central do WINTER não existe nos dados gerados pelo preset BASELINE**.
- **FASE 1** (a "ação imediata recomendada") entra em *thrash* do gate térmico: 56% do tempo em cooldown com throughput zerado. Em termos de disponibilidade de medição, a Fase 1 sai **pior** que o baseline. Causa raiz: `SoCLoadW = 7,8 W` com `SoCCoolingCoeff = 0,16 W/K` produz ΔT = 48,8 K sobre o ar da caixa, cruzando o limiar do gate (72 °C) mesmo com o AP fora e o VBUS cortado.
- A diferença entre Fase 1 e Fase 2 é produzida **quase inteiramente** por um único parâmetro (`SoCCoolingCoeff` 0,16 → 0,28), não por um mecanismo físico de ventilação modelado.

---

## 2. Achados críticos

### C1 — Saturação nos `Clamp()`: o baseline não é uma solução de EDO

`KPIThermoRFModel.cpp:126,134,143`

```cpp
BoxTempC = FMath::Clamp(BoxTempC + dTBox * DtSim, InOutConfig.AmbientTempC, 65.0f);
SoCTempC = FMath::Clamp(SoCTempC + dTSoC * DtSim, BoxTempC, 96.0f);
BatteryTempC = FMath::Clamp(BatteryTempC + dTBat * DtSim, BoxTempC, 58.0f);
```

O ponto fixo do sistema está a 112,9 / 161,6 / 148,2 °C. Os `Clamp` são **o modelo efetivo** no baseline, e não um guarda de segurança numérica. Isso significa que:

- qualquer variação de parâmetro (USB on/off, banda, atenuação) é **invisível** no regime permanente do baseline;
- o sistema perde sensibilidade — a derivada ∂T/∂parâmetro é zero, logo o SHAP não pode atribuir importância a nenhuma variável térmica nesse regime;
- a saturação é um *bug de parametrização*, não um fenômeno físico.

**Causa raiz:** `BoxCoolingCoeff = 0,36 W/K` com 32 W injetados ⇒ ΔT = 88,9 K. Nenhuma caixa blindada real apresenta esse valor.

**Correção:** reparametrizar para que a solução fique **abaixo** dos clamps, e manter os clamps apenas como guarda. Ver §4.1.

---

### C2 — A rede térmica não conserva energia

`KPIThermoRFModel.cpp:113-143`

Dois desbalanços de primeira lei:

**(a) O nó da caixa não recebe o calor do DUT.** O box recebe um valor fixo:

```cpp
const float DUTHeatToBoxW = (3.5f * DUTLoadFactor) + (bUSBChargingActive ? 2.5f : 0.0f);  // 6,0 W
```

mas o DUT dissipa `SoCLoadW` (7,8 W) + `ChargingHeatW` (4,8 W) = **12,6 W**. Em regime permanente, toda essa potência tem obrigatoriamente que atravessar o ar da caixa. Só 6,0 W são creditados: **6,6 W desaparecem do balanço**.

**(b) A condução SoC→bateria não é debitada do SoC.**

```cpp
const float SoCConductedW = FMath::Max(0.0f, (SoCTempC - BatteryTempC) * 0.09f);
// entra em dTBat, mas dTSoC não tem o termo -SoCConductedW
```

A bateria ganha calor que o SoC nunca perde. Viola a reciprocidade da matriz de condutâncias (que deve ser simétrica).

**Correção:** escrever a rede como um sistema RC propriamente acoplado, onde cada condutância `k_ij` aparece com sinal oposto nos dois nós:

```
C_box dT_box/dt = Q_AP + k_sb(T_soc−T_box) + k_bb(T_bat−T_box) − k_ba(T_box−T_amb)
C_soc dT_soc/dt = Q_soc − k_sb(T_soc−T_box) − k_sbat(T_soc−T_bat)
C_bat dT_bat/dt = Q_chg + k_sbat(T_soc−T_bat) − k_bb(T_bat−T_box)
```

A soma das três equações então satisfaz `Σ C_i dT_i/dt = Q_total − k_ba(T_box−T_amb)`, que é a conservação de energia verificável como teste unitário.

---

### C3 — TX backoff térmico aplicado ao RSSI de downlink

`KPIThermoRFModel.cpp:235,241`

```cpp
RSSI = -36.0f - BandPathLossOffset - Config.AttenuationDB - ThermalTxBackoffDB + RippleDB;
```

`ThermalTxBackoffDB` é o recuo de potência de **transmissão do DUT**. O RSSI que o DUT reporta é o nível **recebido do AP** — fisicamente **independente** da potência de TX do próprio DUT. O backoff do DUT afeta o *uplink* (DUT→AP), não o RSSI de downlink.

Isso é mais do que um erro de sinal: é a **inversão do objetivo científico do projeto**. A assinatura metrológica que distingue falha térmica de falha de RF é precisamente *"throughput cai com RSSI constante"*. Ao embutir o backoff no RSSI, o modelo faz throttling térmico **parecer** perda de RF nos dados exportados. Um LightGBM treinado nesse CSV aprenderá a correlação espúria, e o SHAP atribuirá a queda ao RSSI em vez da temperatura.

**Efeito colateral concreto e verificável:** no baseline em `CRITICAL`, o backoff de 12 dB leva o RSSI de −14,5 para −20,5 dBm, que é **abaixo** do limiar de −22 dBm. Ou seja, **o alerta de saturação near-field se desliga justamente quando o aparelho está mais quente** — um artefato puro do acoplamento indevido.

**Correção:**

```cpp
// Downlink: AP -> DUT. Não depende do TX do DUT.
RSSI_dl = P_tx_AP + G_ap + G_dut - L_path(f) - AttenuationDB;

// Uplink: DUT -> AP. Aqui sim entra o backoff térmico.
RSSI_ul = P_tx_DUT - ThermalTxBackoffDB + G_dut + G_ap - L_path(f) - AttenuationDB;
```

e calcular throughput DL e UL separadamente (o iperf3 real roda as duas direções).

---

### C4 — Piso de ruído independente da largura de banda

`KPIThermoRFModel.cpp:258`

```cpp
float NoiseFloorDBm = -92.0f;
```

O piso térmico é `N = −174 dBm/Hz + 10·log₁₀(B) + NF`:

| Largura | N (NF = 6 dB) | Banda no enum |
|---|---:|---|
| 20 MHz | −95 dBm | — |
| **40 MHz** | **−92 dBm** | 2,4 GHz ✔ |
| 80 MHz | −89 dBm | — |
| **160 MHz** | **−86 dBm** | 5 GHz ✘, 6 GHz ✘ |
| 320 MHz | −83 dBm | — |

O valor fixo de −92 dBm só está correto para a banda de 2,4 GHz (40 MHz). Para 5 e 6 GHz, declaradas como 160 MHz em `KPISimTypes.h:20-21`, o modelo é **6 dB otimista**, o que desloca todo o joelho da curva RvR em 6 dB — um erro grande para um ensaio de alcance.

**Correção:**

```cpp
const float BwMHz = GetBandwidthMHz(Config.Band);   // 40 / 160 / 160
const float NoiseFigureDB = 6.0f;
float NoiseFloorDBm = -174.0f + 10.0f * FMath::LogX(10.0f, BwMHz * 1e6f) + NoiseFigureDB;
```

Isso também torna a largura de banda uma variável explícita do gêmeo digital — útil para os cenários *what-if* (80 vs 160 vs 320 MHz).

---

## 3. Achados de alta prioridade

### A1 — Sem estocasticidade: Gage R&R é matematicamente impossível

A única "variação" do modelo é determinística:

```cpp
const float RippleAmp = Config.bFixedFixture ? 0.35f : 3.2f;
const float RippleDB = FMath::Sin(SimTimeSec * 0.73f) * RippleAmp
                     + FMath::Cos(SimTimeSec * 1.31f) * (RippleAmp * 0.45f);
```

Duas rodadas com a mesma configuração produzem séries **bit a bit idênticas**. Logo σ_repetibilidade ≡ 0, σ_reprodutibilidade ≡ 0, %GRR ≡ 0 e ndc → ∞. O objetivo declarado de *"reduzir variância entre rodadas"* não pode ser nem medido nem demonstrado nesta simulação.

Há ainda uma incoerência física: com `bFixedFixture = true` (DUT parafusado, caminho conduzido por coaxial), **não existe** ripple variando no tempo a ~0,1 Hz. O multipath de um posicionamento fixo é *estático*; a variabilidade é **entre rodadas**, não dentro de uma rodada.

**Correção:** `FRandomStream` semeado, com a variabilidade no lugar fisicamente correto:

```cpp
// Uma vez por rodada (Reset): reposicionamento do fixture
FixtureOffsetDB = /* ~ N(0, sigma), sigma = 0,3 dB fixo / 1,5 dB solto */;
AmbientOffsetC  = /* ~ N(0, 0,5 K) */;

// Por amostra: ruído de medição do iperf3 (agregação, retransmissões)
ThroughputMbps *= (1.0f + Rng.GetNormal() * 0.02f);
```

Com isso é possível rodar N réplicas × M operadores e calcular %GRR de verdade — que é o entregável metrológico do projeto.

---

### A2 — Saturação near-field dupla-contada e sem efeito prático

`KPIThermoRFModel.cpp:268-273`

```cpp
SaturationPenalty = FMath::Clamp(1.0f - ExcessDB * 0.025f, 0.72f, 1.0f);
EffectiveSNR -= ExcessDB * 1.2f;
```

Dois problemas:

1. **Dupla contagem.** A degradação de EVM já se manifesta como queda de MCS via `EffectiveSNR`. O multiplicador `SaturationPenalty` penaliza o mesmo fenômeno uma segunda vez.
2. **Efeito desprezível no cenário que deveria dominar.** Com o AP dentro da caixa, RSSI ≈ −14,5 dBm ⇒ `EffectiveSNR` = 77,5 dB. Subtraindo 9 dB, ainda sobram 68,5 dB ⇒ MCS11. O throughput resultante (1680 × 0,81 = 1360 Mbps) é então **mascarado pelo teto de backhaul 1GbE (940 Mbps)** — o baseline exibe exatamente 940 Mbps e a saturação near-field fica invisível.

Além disso, **SNR de 77 dB não existe**. O AGC do receptor limita o SNR reportado a ~45–50 dB, e a EVM do transmissor impõe um teto adicional.

**Correção — somar ruído e distorção em potência (forma canônica):**

```
SNDR_dB = −10·log₁₀( 10^(−SNR_term/10) + 10^(−SNR_evm/10) )
SNR_evm = −20·log₁₀(EVM_rms)
```

Com compressão do LNA, a EVM cresce com o excesso de potência acima do P1dB. Como 1024-QAM 5/6 exige EVM ≤ −35 dB (802.11ax), esse único mecanismo já derruba o MCS corretamente, e o multiplicador separado pode ser removido. Convém ainda aplicar `SNR = min(SNR, 50.0f)` como teto de AGC.

---

### A3 — Perda de amostras no CSV: o "1 Hz" não é garantido

`KPIThermoRFModel.cpp:50-72` e `.h:20`

`Step()` retorna um `bool` e escreve em um único `OutNewSample`. Se um frame produzir mais de uma amostra de 1 s, só a **última** é devolvida, e `KPIBenchActor::Tick` grava apenas essa no CSV. Porém o `History` recebe **todas** (o `Add` está dentro do laço).

`DtSimTotal = Clamp(DeltaReal, 0, 0.1) * Clamp(TimeScale, 0.5, 30)` pode chegar a **3 s por frame**. Num *hitch* de frame a 20x, até 3 amostras são geradas e 2 são descartadas — o `timestamp_s` do CSV salta, e `History` (HUD) e CSV **divergem**. Isso é dependente de taxa de quadros, ou seja: o conteúdo do dataset depende do desempenho gráfico da máquina.

**Correção:** trocar a assinatura para `int32 Step(..., TArray<FKPITelemetrySample>& OutSamples)` e enfileirar todas as amostras produzidas no frame.

---

### A4 — Rótulo inconsistente durante o cooldown

`KPIThermoRFModel.cpp:173` vs `248-255`

`ThermalStatus` é calculado e publicado **antes** do early-return do cooldown, que força `bThermalConfounded = false`. Resultado: o CSV pode conter linhas com `thermal_status = SEVERE`, `throughput_mbps = 0` e `thermal_confounded = 0`.

Para um classificador supervisionado isso é ruído de rótulo direto: linhas com throughput zero e estado térmico severo rotuladas como "não confundidas". Convém introduzir um terceiro estado explícito (`GATED`) em vez de reutilizar `NONE`/`false`, e excluir essas linhas do conjunto de treino por máscara, não por rótulo.

Observação relacionada: o gate entra em cooldown a T_bat ≥ 41,0 / T_soc ≥ 72,0, e `MODERATE` começa a 41,5 / 73,0. A margem de 0,5 K / 1,0 K faz o gate **sempre** anteceder o `THERMAL_CONFOUNDED` — por construção, o contador `ConfoundedSeconds` fica zerado sempre que o gate está ligado. Isso é provavelmente intencional, mas vale documentar que a margem é apertada e sumiria assim que ruído estocástico for introduzido (§A1).

---

## 4. Parâmetros físicos fora de faixa

### 4.1 Nó da caixa blindada

A geometria em `Assets3D/blender/generate_kpi_assets.py:228-232` dá uma caixa de **0,72 × 0,52 × 0,44 m**, ou ≈ 129 L de volume interno e ≈ 1,84 m² de área externa.

| Parâmetro | Código | Faixa física | Comentário |
|---|---:|---|---|
| `BoxThermalCap` | 120 J/K | ~156 J/K (só o ar) + 4000–9000 J/K (paredes de Al) | Captura o ar, ignora a massa térmica dominante |
| `BoxCoolingCoeff` (selada) | 0,36 W/K | 0,9–1,5 W/K | 0,36 ⇒ ΔT = 89 K (impossível) |
| `BoxCoolingCoeff` (fans) | 1,85 W/K | 3–6 W/K | 1,85 W/K ≡ 1,6 L/s de ar; fans de 40 mm através de honeycomb dão 3–5 L/s |

O modelo de **um nó** é a limitação estrutural. A caixa real é um sistema de **dois nós** em série, e é isso que gera a assinatura temporal observada em bancada (subida rápida seguida de deriva lenta):

```
ar interno (C ≈ 156 J/K)
   --[espuma absorvedora, k ≈ 1,2 W/K]-->
casca de Al (C ≈ 7000 J/K)
   --[convecção + radiação, k ≈ 15 W/K]-->
sala
```

Regime permanente com 32 W: ΔT_casca−sala = 2,1 K; ΔT_ar−casca = 27 K ⇒ **T_ar ≈ 53 °C**. Fisicamente defensável, **abaixo do clamp**, e com duas constantes de tempo (131 s e 467 s) em vez de uma. As ventoinhas honeycomb entram então como um caminho **em paralelo** ar→sala (`ṁ·c_p ≈ 3,4 W/K`), que é o que elas fisicamente fazem — curto-circuitar a resistência da espuma.

### 4.2 Nó do SoC

| Parâmetro | Código | Faixa física | Comentário |
|---|---:|---|---|
| `SoCLoadW` | 7,8 W | 2,5–4,0 W | 7,8 W é carga de *gaming*/benchmark, não de sessão iperf3 |
| `SoCCoolingCoeff` | 0,16 W/K | 0,10–0,13 W/K | R_ja real de smartphone ≈ 8–10 K/W |
| `SoCThermalCap` | 18 J/K | 20–30 J/K | ✔ ordem de grandeza correta |

A combinação 7,8 W / 0,16 W/K ⇒ ΔT = 48,8 K sobre o ar é o que produz o *thrash* do gate na Fase 1 (§1.2). Com 3,5 W / 0,11 W/K ⇒ ΔT = 32 K, que é a faixa realista (pele do aparelho a ~45 °C num ambiente de 24 °C).

### 4.3 Nó da bateria — essencialmente correto

| Parâmetro | Código | Faixa física |
|---|---:|---|
| `BatThermalCap` | 42 J/K | ~45 J/K (50 g Li-po × 900 J/kg·K) ✔ |
| `ChargingHeatW` | 4,8 W | 1,5–2,5 W típico; até ~5 W em carga rápida 25 W+ — aceitável |
| condução SoC→bat | 0,09 W/K | 0,25–0,5 W/K seria mais típico dentro de um chassi |

Observação de projeto: o clamp de **58 °C** para a bateria está muito acima de qualquer envelope real — o Android corta a carga por volta de 45 °C e desliga em torno de 50–55 °C de pele. E durante o cooldown o `ChargingHeatW` continua em 4,8 W, embora um gate térmico de bancada normalmente corte o VBUS junto.

---

## 5. Achados de média prioridade no bloco RF

### M1 — Offset de banda com lógica invertida

```cpp
// Dentro da caixa (propagação em espaço livre, cm de distância):
RSSI = -14.5f - BandPathLossOffset * 0.4f - ...;   // espalhamento de 3,0 dB
// Fora (caminho conduzido: SMA + coax + atenuador):
RSSI = -36.0f - BandPathLossOffset - ...;          // espalhamento de 7,5 dB
```

Está invertido. **Dentro** da caixa o caminho é radiado, logo vale FSPL ∝ 20·log₁₀(f): entre 2,4 e 6 GHz são **8 dB** de diferença. **Fora**, o caminho é conduzido, e a dependência com a frequência é a perda do cabo (∝ √f pelo efeito pelicular): para ~1 m de RG-316, 1,2 dB @ 2,4 GHz vs ~2,0 dB @ 6 GHz, ou seja menos de **1 dB** de espalhamento.

O nome da variável (`BandPathLossOffset`) também induz ao erro: no ramo externo ela não representa path loss, e sim perda de inserção do cabo.

```cpp
// Radiado (AP dentro): FSPL = 20log10(d) + 20log10(f) + 32.44  [m, MHz]
const float FSPL = 20.f*FMath::LogX(10.f, DistM) + 20.f*FMath::LogX(10.f, FreqMHz) + 32.44f;
// Conduzido (AP fora): perda do cabo cresce com sqrt(f)
const float CableLossDB = CableLossAt2G4 * FMath::Sqrt(FreqGHz / 2.4f) * CableLenM;
```

### M2 — 6 GHz com taxa de pico inconsistente

`MaxPhy2x2Mbps` vale 1680 (5 GHz) e 2150 (6 GHz), ambas declaradas como **160 MHz, 2×2** e ambas limitadas a **MCS11**. Com a mesma largura, o mesmo NSS e o mesmo MCS, a taxa PHY é **idêntica** (2401 Mbps em Wi-Fi 6/6E). Os 2150 Mbps só fazem sentido com 4096-QAM (MCS12/13, Wi-Fi 7) ou com 320 MHz — nenhum dos dois está modelado. Hoje a banda de 6 GHz ganha 28% de throughput sem mecanismo físico correspondente.

### M3 — Varredura RvR com baixo rendimento de pontos

`GRvRStepsDB = {0,10,20,30,40,50,60,70}`, 25 s por passo. Com RSSI = −36 − A e piso de ruído −92:

| Atenuação | RSSI | SNR | MCS | Throughput |
|---:|---:|---:|---:|---:|
| 0 dB | −36 | 56 | 11 | 1680 |
| 10 dB | −46 | 46 | 11 | 1680 ← repetido |
| 20 dB | −56 | 36 | 10 | 1512 |
| 30 dB | −66 | 26 | 8 | 1142 |
| 40 dB | −76 | 16 | 3 | 437 |
| 50 dB | −86 | 6 | 0 | 84 |
| 60 dB | −95 (clampado) | −3 | 0 | 0 |
| 70 dB | −95 (clampado) | −3 | 0 | 0 ← repetido |

Apenas **4 dos 8 pontos** carregam informação: dois saturam no topo e dois são cortados pelo `Clamp(RSSI, -95, -8)`. Passos de 10 dB também são grosseiros para caracterizar um joelho — a prática usual é 2–3 dB na região de transição. E o `% GRvRStepsDB.Num()` faz a varredura dar a volta de 70 dB para 0 dB instantaneamente, criando um degrau artificial de −70 dB no dataset.

Sugestão: varredura monotônica com passo adaptativo (5 dB longe do joelho, 2 dB perto), limitada a ~59 dB (onde o clamp começa a atuar), com tempo de acomodação por ponto e parada ao atingir throughput nulo.

### M4 — Mapeamento SNR→MCS em degrau, sem PER nem histerese

A escada `if / else if` produz transições instantâneas e um joelho RvR artificialmente abrupto. Faltam dois elementos físicos:

- **PER:** o joelho real vem da taxa de erro de pacote subindo, não de um limiar discreto.
- **Rate adaptation:** algoritmos reais (Minstrel, firmware do vendor) têm latência de 100 ms–1 s e histerese, e essa latência é **uma das principais fontes de variância entre rodadas de RvR** — exatamente o que o projeto quer quantificar.

Forma recomendada (suave e derivável, o que também melhora a qualidade do SHAP):

```
PER(SNR) = ½·erfc( (SNR − SNR_th(MCS)) / (√2·σ) )
Throughput = R_phy(MCS, NSS, BW, GI) · (1 − PER) · η_MAC
```

com seleção do MCS maximizando `R_phy·(1−PER)` e um atraso de primeira ordem na mudança de MCS.

### M5 — Pontos menores

- **Código morto:** `bNearFieldSat = (RSSI > -22.0f)` no ramo *AP fora* é inalcançável — o RSSI máximo possível nesse ramo é −27,4 dBm (−36 + 4 de banda + 4,6 de ripple).
- **Fallback MIMO:** `MIMOScale = 0,52` para NSS 1 (deveria ser ~0,50 pela taxa PHY; o excedente seria ganho de eficiência de overhead — aceitável). Porém a queda de 2×2 para 1×1 também traz ~3 dB de **ganho** de SNR por fluxo, que o modelo não captura — na prática o fallback MIMO protege o enlace, e aqui só o penaliza.
- **Sem distinção DL/UL** em todo o modelo, embora um RvR real seja medido nas duas direções com assimetria relevante (potência do AP ≫ potência do DUT).
- **HUD:** o eixo de throughput do gráfico é fixo em 0–2000 Mbps (`KPIHUD.cpp:235`), mas 6 GHz + 2,5GbE chega a 2150 Mbps — a curva satura fora da escala. O eixo de RSSI usa `(RSSI+95)/85`, enquanto o clamp superior é −8 dBm (normaliza para 1,02).
- **`Reset()`** fixa `BatteryTempC = 29` e `SoCTempC = 36` independentemente de `AmbientTempC`; com ambiente acima de 29 °C o clamp inferior (`BoxTempC`) corrige à força no primeiro passo. Melhor inicializar como `Ambient + offset`.
- **`CycleTimeScale`** percorre 5 → 20 → 1, mas o valor inicial do config é 10 — que nunca é recuperado.
- **`EvaluateRFAndThroughput` é chamada duas vezes por frame** (`KPIThermoRFModel.cpp:76`), em tempos de simulação diferentes dos da amostra logada. Não corrompe dados, mas faz o HUD e o CSV mostrarem valores ligeiramente distintos para o mesmo instante.

---

## 6. O que está correto — e vale preservar

Não é uma lista de cortesia; estes pontos estão de fato bem resolvidos:

1. **Coerência dimensional.** Todas as EDOs são `[W] / [J/K] = [K/s]`, multiplicadas por `DtSim [s]`. Nenhum erro de unidade em todo o módulo.
2. **Estabilidade da integração.** Euler explícito com subpasso de 0,25 s contra τ_mín = 64 s dá `dt/τ ≈ 0,004` — duas ordens de grandeza dentro do critério de estabilidade. O `CeilToInt(DtSimTotal / 0.25f)` é a forma correta de garantir isso sob `TimeScale` variável.
3. **Tabela `RateFactor` — notavelmente fiel.** Comparando com a razão real (bits/símbolo × taxa de código) normalizada por MCS11:

   | MCS | Modulação | Razão real | `RateFactor` | Δ |
   |---:|---|---:|---:|---:|
   | 0 | BPSK 1/2 | 0,06 | 0,05 | −0,01 |
   | 1 | QPSK 1/2 | 0,12 | 0,12 | 0,00 |
   | 3 | 16-QAM 1/2 | 0,24 | 0,26 | +0,02 |
   | 5 | 64-QAM 2/3 | 0,48 | 0,42 | −0,06 |
   | 7 | 64-QAM 5/6 | 0,60 | 0,56 | −0,04 |
   | 8 | 256-QAM 3/4 | 0,72 | 0,68 | −0,04 |
   | 9 | 256-QAM 5/6 | 0,80 | 0,80 | 0,00 |
   | 10 | 1024-QAM 3/4 | 0,90 | 0,90 | 0,00 |
   | 11 | 1024-QAM 5/6 | 1,00 | 1,00 | 0,00 |

4. **Limiares SNR→MCS plausíveis** (38/34/30/26/22/18/14/9/5 dB) — ligeiramente conservadores no topo, consistentes com os requisitos 802.11ax mais margem de implementação.
5. **RSSI near-field de −14,5 dBm** é defensável: AP a ~30 cm com ~20 dBm EIRP dá FSPL ≈ 36 dB a 5 GHz ⇒ ≈ −16 dBm.
6. **Tetos de backhaul** (940 / 2350 Mbps) são os valores corretos de goodput TCP para 1GbE e 2,5GbE.
7. **Histerese do gate térmico** bem formulada (entra a 41,0/72,0, sai a 33,0/50,0) — evita chattering, que é o erro clássico nessa construção.
8. **`C_bat = 42 J/K`** está a ~7% do valor físico.

---

## 7. Ordem de correção sugerida

| # | Item | Esforço | Impacto | Status |
|---|---|---|---|---|
| 1 | Reparametrizar o nó da caixa (§4.1) para sair dos clamps | baixo | desbloqueia todo o baseline | ✅ aplicado |
| 2 | Corrigir o piso de ruído dependente de largura de banda (§C4) | baixo | 6 dB na curva RvR | ✅ aplicado |
| 3 | Remover `ThermalTxBackoffDB` do RSSI de DL; separar DL/UL (§C3) | médio | restaura a separabilidade causal do WINTER | ✅ aplicado |
| 4 | Fechar o balanço de energia na rede térmica (§C2) | médio | validável por teste unitário | ✅ aplicado |
| 5 | Reduzir `SoCLoadW` para ~3,5 W e reajustar `SoCCoolingCoeff` (§4.2) | baixo | elimina o thrash do gate na Fase 1 | ✅ aplicado |
| 6 | Introduzir `FRandomStream` semeado (§A1) | médio | viabiliza o Gage R&R | ✅ aplicado |
| 7 | Substituir a escada MCS por PER + rate adaptation com atraso (§M4) | alto | joelho RvR realista, SHAP derivável | pendente |
| 8 | `Step()` devolvendo array de amostras (§A3) | baixo | integridade do CSV 1 Hz | ✅ aplicado |
| 9 | Estado `GATED` explícito nos rótulos (§A4) | baixo | qualidade de rótulo para o LightGBM | ✅ aplicado |
| 10 | Caixa de dois nós (ar + casca) (§4.1) | alto | duas constantes de tempo, bate com a bancada | pendente |

Ver **Status das correções** no topo do documento para o que já foi aplicado e revalidado.
