# Revisão do Projeto e da Documentação (Obsidian) — Bancada KPI Wi-Fi / Gêmeo Digital

**Data:** 2026-12-09
**Escopo auditado:**
- Código: `Source/SimulacaoKPI/` (19 arquivos, ~5.500 linhas C++), `Config/DUT_Profiles_6Tiers.json`, `Assets3D/blender/generate_kpi_assets.py`, `README.md`, `REVISAO_FISICA_MATEMATICA.md`.
- Documentação (vault `Databook`): `Projetos/Bancada KPI Wi-Fi — Gêmeo Digital/00` a `07` + a nota de portfólio `Projetos/01 - Automação de Engenharia & QA/Otimização de Bancada KPI Wi-Fi...`.

**Método:** leitura do código como fonte da verdade e confronto, item a item, com o que cada documento afirma.

---

## ✅ Status das correções (aplicadas em 2026-12-09)

Todos os itens de `A` e `B` foram aplicados, **exceto** `B4` e `B5`, que dependem de rodar a simulação e gerar dados (viraram `E4.12` e `E4.14` no backlog).

| Item | O que foi feito |
| :--- | :--- |
| `A1` | `04 §2.1` reescrito: 4 nós, tabelas de fontes/condutâncias/capacidades com os valores reais, e ponteiro para o teste de conservação. |
| `A2` | `05 §5` passou a mostrar o schema real do `DUT_Profiles_6Tiers.json` + tabela de como cada campo entra na física. |
| `A3` | Toast agora lê `FKPIThermoRFModel::GetRvRMaxAttenuationDB()`; README corrigido. Não pode mais divergir da grade. |
| `A4` | "30 colunas" uniformizado em `06` e `07`; as menções históricas em `01 (E4.6/E4.7)` ficaram como registro. |
| `A5` | Piso de ruído por banda documentado em `04 §2.3`, **incluindo** a dependência de `DUT.MaxBandwidthMHz` (nova nota em `07 §4.2`). |
| `A6` | Novo `04 §2.4` com os dois ramos do gate; `01 (E2.2)` e `07 §3.2` atualizados; toast do `[G]` corrigido. |
| `A7` | `README.md` reescrito: 15 FBX, 6 luzes, `KPISetupModule` e HUD AR na arquitetura, teclas `I`/`H`/`[`/`]`/`O`/`M`, nota do TimeScale inicial. |
| `A8` | `05_Projetos_Dev` → `05_Code` em `01`, `02` e `04`. |
| `A9` | Link do Backlog na nota de portfólio apontava para o **WiFiLens**; corrigido e adicionados os links para `06` e `07`. |
| `A10` | `02 §2` agora distingue os $-22\text{ dBm}$ do modelo da regra de bolso de $-20\text{ dBm}$ da bancada. |
| `A11` | Resolvido **medindo**: o resíduo real é $\approx 2\times10^{-2}\text{ W}$. Corrigido no código, em `06` e em `07 §4.1`. |
| `A12` | `01 (E4.5)` → 15 FBX; `updated:` de todas as notas; `05` passou a `status: integrado`; mermaid de `04` com todas as teclas. |
| `B1` | `git init` + `.gitattributes`. Dois commits: o estado anterior e esta rodada de correções. |
| `B2` | `catalogo_samples.db` movido para `D:\05_Code\_NDA_SAM\`, fora da árvore do projeto. Registrado em `R4` e no `README`. |
| `B3` | 3 testes `Simulacao.KPI`, todos passando. `StepPhysics()` refatorado sobre `FKPIThermalNetwork` para que o teste leia os mesmos números da simulação. |
| `B6` | Fallback de 6 GHz (`5 GHz × 1,25`) documentado em `05 §5` com aviso de que é estimativa, não medição. |
| `B7` | Linha de comando do `KPIGenerateMapCommandlet` no `README`, e a dos testes em `04 §4`. |
| `B4` | ⏳ **Pendente** → `E4.12`: versionar CSV de referência + script do `%GRR`. |
| `B5` | ⏳ **Pendente** → `E4.14`: `Saved/WINTER_Telemetry/` ainda vazio. |

### Dois achados que só apareceram ao escrever os testes

1. **Com o gate armado, `THERMAL_CONFOUNDED` nunca acontece.** Os limiares do gate ($41{,}0$ / $72{,}0$) ficam logo **abaixo** dos do `MODERATE` ($41{,}5$ / $73{,}0$), então a bancada pausa antes de o Android reportar o estado. Medido em 3600 s de Baseline: **3097 `GATED` / 0 `CONFOUNDED`** com o gate armado, contra **3065 `CONFOUNDED` / 0 `GATED`** com ele desligado. Não é bug — é exatamente a troca que o experimento A/B (`E2.4`) existe para quantificar —, mas não estava documentado em lugar nenhum e muda como o dataset do WINTER deve ser montado.
2. **Com o AP dentro da caixa, o gate não volta a liberar o tráfego.** A retomada exige $T_{\text{bat}} \le 33^\circ\text{C}$, mas o ar da caixa estabiliza em $\approx 43^\circ\text{C}$ — a bateria não tem como descer abaixo disso. Fisicamente coerente, e é o argumento mais forte de que a Baseline é irrecuperável sem tirar o AP; na prática, porém, apertar `[G]` no preset `1` congela a rodada. Virou `E4.13` para decisão.

---

## Veredito em uma linha

O código está em bom estado e **à frente** da documentação. Os problemas não são de qualidade técnica — são de **sincronização**: o `README.md` e a seção `§2` do documento `04` ainda descrevem a versão v1 do simulador (3 nós térmicos, 7,8 W no SoC, 4,8 W na bateria), que o próprio `REVISAO_FISICA_MATEMATICA.md` já registra na coluna "Antes". Fora isso, há dois riscos estruturais reais: **o projeto não está sob controle de versão** e **há uma cópia do banco NDA do SAM dentro da pasta do projeto**.

---

## A. Divergências entre código e documentação

Severidade: 🔴 induz erro técnico · 🟠 desatualizado · 🟡 cosmético

### 🔴 A1 — Documento `04 §2.1` descreve um modelo térmico que não existe mais

O `§2.1` se intitula "Balanço Térmico Acoplado (**3 ODEs**)" e traz os parâmetros da v1. O código tem **4 nós** (`BoxTempC`, `ShellTempC`, `SoCTempC`, `BatteryTempC`) e outros valores:

| Documento `04 §2.1` | Código (`KPIThermoRFModel.cpp`) |
| :--- | :--- |
| `k_box = 0,36 W/K` selada · `1,85 W/K` com fans | Série `K_AirShell = 2,250` + `K_ShellAmbient = 8,500` ⇒ `K_eq ≈ 1,78`; fans em paralelo `K_FanMassFlow = 3,020` ⇒ `K_eq ≈ 4,80` (linhas 311–313) |
| `P_SoC = 7,8 W` ativo | `DUT.SoCLoadW × DVTThermalPenalty` = **2,6 a 5,2 W** conforme o perfil SAM; `0,8 W` em cooldown (linha 304) |
| `P_PMIC = 4,8 W` → **bateria** | Separado em dois nós: `BoardPMICW` 1,8–2,7 W → **ar da caixa**; `ChargingCellW` 0,25–0,42 W → **bateria** (linhas 305–306) |
| (não existe) | `T_shell` — casca de alumínio, `C = 4800 J/K`, constante de tempo lenta |

O mesmo documento, na tabela do `§1`, já diz corretamente "rede RC conservativa de **4 nós**". Ou seja, o `§2.1` é um bloco órfão da v1 que sobreviveu à reescrita. **É o achado mais grave da revisão**, porque é a seção que alguém abriria para checar a física. O `§4.1` do documento `07` já tem a versão correta e pode ser a fonte para reescrever o `§2.1`.

### 🔴 A2 — Exemplo de `DUT_Profile.json` no documento `05` não é o arquivo real

O documento `05 §5` mostra um "Exemplo de `DUT_Profile.json` Consumível pela Unreal Engine 5.5" com `thermal_params: { soc_load_watts: 7.8, charging_heat_watts: 4.8 }`. O arquivo real `Config/DUT_Profiles_6Tiers.json` usa outro schema inteiro — `wifi_profile{}` / `thermal_profile{}` com `soc_load_w`, `charging_cell_w`, `board_pmic_w`, `soc_cap_jk`, `bat_cap_jk`, `dvt_thermal_penalty` — e nenhum perfil chega perto de 7,8 W / 4,8 W. Como `E5.1`–`E5.3` estão concluídos, o documento deveria mostrar o schema real, não o rascunho de arquitetura.

### 🔴 A3 — Varredura RvR anunciada como "0 → 70 dB" (erro no código **e** no README)

`README.md` e o *toast* em `KPIBenchActor.cpp:684` dizem `0 -> 70 dB`. As grades reais (`KPIThermoRFModel.cpp:7–8`) vão até **60 dB** (40 MHz) e **50 dB** (160 MHz) — justamente porque o `§M3` encurtou a grade quando o piso de ruído por banda matou os pontos altos. Correção sugerida: montar a string a partir de `GetRvRStepsForBand().Last()` em vez de texto fixo.

### 🟠 A4 — Contagem de colunas do CSV inconsistente entre documentos

O header real tem **30 colunas** (`KPICSVLogger.cpp:64`).

| Onde | Diz | Situação |
| :--- | :---: | :--- |
| `04` (tabela e mermaid) | 30 | ✅ correto |
| `01 — E5.3` | 30 | ✅ correto |
| `01 — E4.6` / `E4.7` | 25 / 27 | histórico, aceitável |
| `07` (mermaid do `§2`) | **27** | ❌ induz erro |
| `06` (entrada 04/12 e "próximo passo") | **27** | ❌ induz erro |

### 🟠 A5 — Piso de ruído por banda ausente no documento `04 §2.3`

Foi uma das correções centrais da revisão física e está bem documentada no `07 §4.2`, mas o `§2.3` do `04` ("Modelo RF, Saturação, RvR e Backhaul") não a menciona. Além disso, **nenhum documento registra** que a largura efetiva também depende do perfil do DUT: `EffectiveBwMHz = min(BW da banda, max(20, DUT.MaxBandwidthMHz))`. Para os perfis `BASIC_*` (80 MHz), o piso fica em ≈ **−89 dBm**, não −86.

### 🟠 A6 — Gate térmico documentado só pela bateria

Documentos `01 (E2.2)`, `02 §3` e `07 §3.2` descrevem o gate como `T_bat ≥ 41 °C` → pausa, `T_bat ≤ 33 °C` → retoma. O código (`KPIThermoRFModel.cpp:263`) também dispara por **`T_soc ≥ 72 °C`** e exige **`T_soc ≤ 50 °C`** para retomar. A omissão importa: nos perfis `HIGH_*` (5,2 W de SoC) é o ramo do SoC que dispara primeiro.

### 🟠 A7 — `README.md` está no estado pré-07/12

- "importa automaticamente os **11** `.fbx`" → são **15** (o commandlet usa glob `*.fbx`, `KPIGenerateMapCommandlet.cpp:266–268`).
- "**4** `ARectLight` de teto" → são **6** (`KPIGenerateMapCommandlet.cpp:107–118`). Os documentos `04` e `06` já dizem 6.
- A seção "Arquitetura C++" **não lista `KPISetupModule.h/.cpp`** — que é o maior arquivo do projeto (865 + 356 linhas) e a entrega `E4.9` inteira. Também não menciona o HUD AR (`E4.10`).
- A tabela de teclas omite `[I]` (USB 2.0/3.0), `[H]` (fixture) e `[` / `]` + `[O]` (rack modular).
- "Velocidade da simulação (1x / 5x / 20x)": a bancada **começa em 10x** (`FKPIConfig::TimeScale = 10.0f`) e o ciclo é 10 → 20 → 1 → 5 → 20 → …; 10x nunca volta.

### 🟠 A8 — Caminho do projeto errado em 3 documentos

`04 §3`, `01 (E4.1)` e `02 §5` citam `D:\05_Projetos_Dev\Simulacao_KPI_WiFi`. O caminho real é `D:\05_Code\Simulacao_KPI_WiFi` (como os documentos `00` e o cabeçalho do `04` já trazem).

### 🟠 A9 — Link do "Backlog" na nota de portfólio aponta para outro projeto

Em `Projetos/01 - Automação de Engenharia & QA/Otimização de Bancada KPI Wi-Fi — Controle Térmico, RF e Telemetria (Android DUT).md`, o link `📋 Backlog` é `[[Projetos/WiFiLens/01 - Backlog e Roadmap (Épicos, Decisões e Critérios de Aceite)]]` — o backlog do **WiFiLens**, não deste projeto. Deveria ser `Projetos/Bancada KPI Wi-Fi — Gêmeo Digital/01 - ...`. A mesma nota ainda não linka os documentos `06` e `07`.

### 🟡 A10 — Limiar de saturação *near-field*: −20 vs. −22 dBm

Código e documento `07`: `GSaturationOnsetDBm = -22.0f`. Documento `02 §2` e a nota de portfólio usam `-20 dBm`. Padronizar (o `-20` é a regra de bolso de bancada; se for intencional, vale dizer isso no `02`).

### 🟡 A11 — Resíduo da 1ª Lei: `~1e-14 W` vs. `1e-3 W`

Documentos `06` e `07 §4.1` afirmam `~1e-14 W`; o comentário do código (`KPIThermoRFModel.cpp:285`) diz `verified at 1e-3 W`. São duas ordens de grandeza muito diferentes para a mesma verificação, e **nenhum teste no repositório reproduz qualquer uma delas** (ver B3).

### 🟡 A12 — Outros desalinhamentos menores

- `01 (E4.5)`: "10 `.fbx`" → 15.
- Front-matter: `05` está `updated: 2026-12-03` / `status: arquitetura-pronta`, enquanto o Hub `00` já marca "🟢 Integrado (6 Perfis SAM)" e `E5.1–E5.3` estão `[x]`. `02` e `03` também parados em 03/12.
- Mermaid do `04`: lista as teclas "1-4, P, U, I, H, F, G, Q/E, V, C, R" e omite `B`, `N`, `X`, `T`, `J/K`, `TAB`.
- Legenda de teclas do próprio HUD (`KPIHUD.cpp:577–601`) omite `[T]`, `[M]`, `[TAB]` e o rack `[ / ] + [O]`.

---

## B. Riscos e lacunas do projeto (fora da documentação)

### 🔴 B1 — O projeto não está sob controle de versão

Existe um `.gitignore` bem feito (ignora `Binaries/`, `Intermediate/`, `Saved/`, `Banco de Dado/`, `*.db`), mas **`D:\05_Code\Simulacao_KPI_WiFi` não é um repositório git**. São ~5.500 linhas de C++ mais 572 de Python sem histórico, sem *diff*, sem como voltar atrás de uma reparametrização térmica. O `.gitignore` mostra que a intenção já existia — falta só o `git init` e o primeiro commit. É o risco mais alto do projeto hoje.

### 🔴 B2 — Cópia do banco NDA do SAM dentro da pasta do projeto

`Banco de Dado/catalogo_samples.db` (147 KB) está **dentro** do diretório do gêmeo digital. O documento `05 §5` define um firewall estrito de NDA e o `01 (R4)` classifica vazamento como risco **Crítico** — mas nenhum documento registra que essa cópia existe aqui. O `.gitignore` protege o caso do git; não protege zip, backup, OneDrive nem a publicação *clean-room* prevista em `E6.2`. Recomendação: mover o `.db` para fora da árvore do projeto e fazer o `sam_to_twin_profile.py` apontar para o caminho externo.

### 🟠 B3 — Nenhum teste automatizado reproduz as verificações da revisão física

O `REVISAO_FISICA_MATEMATICA.md` descreve verificações numéricas sérias (conservação de energia, regimes permanentes a 3600 s, `%GRR`), mas todas foram feitas por "reimplementação independente" fora do repositório. Hoje, mexer em `K_AirShell` ou em `GMCSLevels` quebraria a conservação de energia **em silêncio**. Dois testes `FAutomationTestBase` baratos já fechariam o buraco:
1. resíduo da 1ª Lei em regime permanente `< 1e-3 W`;
2. `ValidSeconds + ConfoundedSeconds + GatedSeconds == nº de amostras emitidas` (invariante que o próprio código documenta).

### 🟠 B4 — Os números de `%GRR` (8,7% / 13,9%) não são reproduzíveis a partir do repositório

Esses valores aparecem em quatro documentos (`01`, `04`, `06`, `07`) como resultado consolidado, mas não há script de análise nem CSV de referência versionado. É exatamente o número que uma banca ou um *Invention Disclosure* vai pedir para reproduzir. Vale versionar o CSV de referência + o notebook/script que calcula a ANOVA.

### 🟠 B5 — O formato de 30 colunas nunca foi validado de ponta a ponta

`Saved/WINTER_Telemetry/` não existe — nenhum CSV foi gerado. O próximo passo de 04/12 no documento `06` ("apertar `[C]` e inspecionar um CSV real") segue pendente, e o WINTER ainda não consumiu uma linha sequer deste exportador.

### 🟡 B6 — Perfis `MID_*` declaram 6 GHz sem teto de 6 GHz

`MID_01` e `MID_02` têm `supports_6ghz: true` mas não têm `max_goodput_6ghz_mbps`. O loader cai no fallback `5 GHz × 1,25` (`KPISetupModule.cpp:753`), gerando 1900 / 2100 Mbps. Funciona, mas é um número inventado por cima de dados que vieram do SAM. Melhor declarar no JSON ou documentar o fallback no `05`.

### 🟡 B7 — Não há instrução de como regenerar os mapas

O `UKPIGenerateMapCommandlet` é a peça que constrói o projeto inteiro, mas a linha de comando (`UnrealEditor-Cmd.exe <uproject> -run=KPIGenerateMap`) não aparece em nenhum documento nem no README. Quando houver repositório, ninguém consegue reconstruir a partir do zero.

---

## C. O que está bem feito (e deve ser preservado)

- **Separação Downlink/Uplink com o *TX backoff* apenas no uplink.** É o melhor acerto de modelagem do projeto: entrega ao SHAP duas colunas genuinamente ortogonais (`rssi` carregando só RF, `tx_backoff_db` / `rssi_ul` carregando só térmico). Sem isso a pergunta de pesquisa `RQ3` não teria resposta.
- **`EKPISampleQuality` com `GATED` separado de `THERMAL_CONFOUNDED`.** Evita o erro clássico de treinar com zeros que nunca foram medidos. O comentário no código explicando *por que* a linha deve ser mascarada vale mais que a maioria da documentação.
- **Invariantes baratas e bem escolhidas:** matriz de condutância simétrica (1ª Lei fechada por construção) e os três contadores que somam exatamente o número de amostras.
- **`UKPISetupModule` com `ApplyToConfig()`**: os módulos projetam parâmetros no `FKPIConfig` sem tocar no núcleo físico. É a decisão de arquitetura que vai permitir topologias de falha sem criar preset novo.
- **Documento `07`** é genuinamente bom — didático sem perder rigor, e é hoje a fonte mais confiável da física do simulador.

---

## D. Ordem de correção sugerida

| # | Ação | Onde | Esforço |
| :-: | :--- | :--- | :---: |
| 1 | `git init` + primeiro commit | `D:\05_Code\Simulacao_KPI_WiFi` | 5 min |
| 2 | Mover `Banco de Dado/catalogo_samples.db` para fora do projeto | projeto | 5 min |
| 3 | Reescrever `04 §2.1` a partir do `07 §4.1` (4 nós, valores reais) | Obsidian `04` | 30 min |
| 4 | Trocar o exemplo de JSON do `05` pelo schema real | Obsidian `05` | 15 min |
| 5 | Corrigir "0 → 70 dB" no `README.md` e em `KPIBenchActor.cpp:684` | projeto | 10 min |
| 6 | Atualizar `README.md` (15 FBX, 6 luzes, `KPISetupModule`, teclas `I`/`H`/`[`/`]`/`O`) | projeto | 20 min |
| 7 | Uniformizar "30 colunas" em `06` e `07`; `−22 dBm` em `02` | Obsidian | 10 min |
| 8 | Corrigir caminho `05_Projetos_Dev` → `05_Code` (`01`, `02`, `04`) e o link do Backlog na nota de portfólio | Obsidian | 10 min |
| 9 | Documentar o ramo `T_soc` do gate térmico e o piso de ruído dependente do perfil | Obsidian `04`, `07` | 15 min |
| 10 | Dois testes de automação (1ª Lei + soma dos contadores) | `Source/` | 1–2 h |
| 11 | Rodar o mapa A/B, exportar o CSV e versionar um de referência + script de `%GRR` | projeto | meio dia |
