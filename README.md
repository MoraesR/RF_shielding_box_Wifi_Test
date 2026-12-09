# Simulação KPI Wi-Fi — Gêmeo Digital Termo-RF (Unreal Engine 5.5)

Simulação 3D interativa em **Unreal Engine 5.5 (C++)** da bancada de testes **KPI Wi-Fi em DUTs Android** com *Shield Box*, modelagem acoplada de **efeito estufa / *thermal throttling* (`ThermalHAL`) / saturação *near-field* / curva RvR / ventilação *Honeycomb*** e exportação de telemetria a **1 Hz (CSV de 30 colunas)** compatível com o pipeline **WINTER (LightGBM + SHAP)**.

## Como Executar
1. Abra `Simulacao_KPI_WiFi.uproject` na **Unreal Engine 5.5** (`D:\Epic\UE_5.5`).
2. Escolha o mapa em `Content/Maps/`:
   - **`L_Bancada_KPI_WiFi`** — Bancada individual no laboratório RF ampliado (`11,0 × 8,4 × 3,6 m`).
   - **`L_Laboratorio_AB_KPI_WiFi`** — **Teste A/B lado a lado**: `SetupA_Baseline` (AP dentro + carga USB + 1GbE) vs. `SetupB_Otimizado` (AP fora + VBUS off + Fans Honeycomb + Gate + 2.5GbE) com barra comparativa de ganho (`Δ Mbps`, `Δ °C`) no HUD e tecla **`[TAB]`** para alternar o foco entre A e B!
3. Pressione **Play (`Alt + P`)** para iniciar a simulação interativa.
   - A *Shield Box* usa **tampa transparente (`M_ShieldBox_GlassLid`)** quando fechada (para enxergar o interior e saber claramente que está vedada) e desaparece ao abrir com **`[X]`**.
   - A simulação **inicia em 10x** de velocidade; **`[T]`** percorre `20x → 1x → 5x → 20x …`.

### Regenerar os mapas do zero (importa os FBX e reconstrói os dois `.umap`)
```powershell
& "D:\Epic\UE_5.5\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\05_Code\Simulacao_KPI_WiFi\Simulacao_KPI_WiFi.uproject" -run=KPIGenerateMap -unattended -nopause
```

## Controles Rápidos na Simulação

### Presets e simulação
| Tecla | Ação |
| :---: | :--- |
| **`1`** | **Preset BASELINE (Setup Atual):** AP dentro da caixa (+26 W), carga USB ativa, USB 3.0 EMI, sem fans, backhaul 1GbE |
| **`2`** | **Preset FASE 1:** AP fora via SMA, VBUS cortado, *Gate* Térmico, *fixture* fixo, atenuação 4 dB |
| **`3`** | **Preset FASE 2:** + Ventoinhas *Honeycomb* externas + Atenuador calibrado + Backhaul 2.5GbE |
| **`4`** | **Preset FASE 3 / WINTER:** + Varredura RvR automática + coleta CSV 1 Hz |
| **`T`** | Velocidade da simulação (**1x / 5x / 20x**, começa em 10x) |
| **`C`** | Exportar CSV WINTER (30 colunas) para `Saved/WINTER_Telemetry/` |
| **`R`** | Nova rodada (novo sorteio de *fixture*/ambiente; o CSV **acumula** as rodadas por `run_index`) |

### Hardware da bancada
| Tecla | Ação |
| :---: | :--- |
| **`P`** | Mover AP entre **Dentro** e **Fora** da *Shield Box* |
| **`U`** | Ligar / Cortar **Carga USB (VBUS)** |
| **`I`** | Alternar cabo **USB 2.0 blindado** ↔ **USB 3.0** (liga/desliga a EMI de 2,4 GHz) |
| **`H`** | Acoplar / Desacoplar o ***Fixture* RF-transparente** (muda a reprodutibilidade entre rodadas) |
| **`F`** | Ligar / Desligar **Ventoinhas RF Honeycomb** |
| **`G`** | Ligar / Desligar **Gate Térmico Automático** |
| **`B`** | Alternar banda (**2.4 GHz / 5 GHz / 6 GHz**) |
| **`N`** | Alternar backhaul (**1GbE / 2.5GbE**) |
| **`Q` / `E`** | Diminuir / Aumentar **Atenuação RF** (`-5` / `+5 dB`) |
| **`V`** | Iniciar / Pausar **Varredura RvR Automática** (grade adaptativa: `0 → 60 dB` em 40 MHz, `0 → 50 dB` em 160 MHz) |
| **`J` / `K`** | Trocar o **DUT ativo** entre os **6 perfis reais do SAM** (`Config/DUT_Profiles_6Tiers.json`: 2 Básicos, 2 Médios, 2 High) |

### Rack modular, câmera e visualização
| Tecla | Ação |
| :---: | :--- |
| **`[` / `]`** | Navegar entre os **8 módulos** *plug-and-play* da bancada |
| **`O`** | **Acoplar / Desacoplar** o módulo selecionado (permite topologias parciais ou de falha) |
| **`X`** | Abrir / Fechar tampa da *Shield Box* (modo inspeção — a física segue vedada) |
| **`M`** | Libera / trava o cursor do mouse (com o cursor livre, os *switches* do HUD ficam clicáveis) |
| **`WASD` + Mouse** | Movimentação livre no laboratório (`Space`/`Ctrl` sobe/desce, `Shift` acelera) |
| **`TAB`** | Alternar foco entre **Setup A** e **Setup B** (no mapa A/B) |

## Arquitetura C++ (`Source/SimulacaoKPI/`)
- `KPISimTypes.h` — Presets, enums (`EKPIPreset`, `EWiFiBand`, `EThermalHALStatus`, `EKPISampleQuality`) e structs `FKPIDUTProfile` / `FKPIConfig` / `FKPITelemetrySample`.
- `KPIThermoRFModel.h/.cpp` — Motor físico acoplado: **rede RC conservativa de 4 nós** ($T_{\text{box}}$ ar interno, $T_{\text{shell}}$ casca de alumínio, $T_{\text{soc}}$, $T_{\text{bat}}$), máquina de estados `ThermalHAL`, piso de ruído por largura de banda, separação **Downlink/Uplink**, PER logístico com histerese, saturação *near-field*, EMI USB 3.0, varredura RvR adaptativa, teto de backhaul e estocasticidade semeada para Gage R&R.
- `KPISetupModule.h/.cpp` — **Arquitetura modular *plug-and-play* (E4.9)**: base abstrata `UKPISetupModule` (`USceneComponent`) + 8 subclasses de hardware (`UKPIAccessPointModule`, `UKPIRFAttenuatorModule`, `UKPIHoneycombFansModule`, `UKPIVBUSHubModule`, `UKPIDUTFixtureModule`, `UKPIUSBCableModule`, `UKPILANInterfaceModule`, `UKPIDUTModule`). Cada módulo projeta seus parâmetros no `FKPIConfig` via `ApplyToConfig()` sem tocar no núcleo físico.
- `KPIBenchActor.h/.cpp` — Estrutura fixa da bancada (mesa ESD, *shield box* + tampa translúcida, notebook QA), registro dinâmico dos módulos (`CoupleModule`, `DecoupleModule`, `AttachNewModule`, `DetachModuleBySlot`, `RebuildConfigFromModules`), mapa de calor no DUT, ondas RF e linhas de fluxo de ar/calor.
- `KPIHUD.h/.cpp` — **HUD AR / Glassmorphic (E4.10)**: pílulas flutuantes, barras de sinal Wi-Fi, card do *Data Quality Gate* com barra empilhada, grade de *keycaps*, *toggle switches* clicáveis, gráfico holográfico de 240 s e *callouts* AR projetados em 3D.
- `KPICSVLogger.h/.cpp` — Exportador CSV **1 Hz / 30 colunas** pronto para o **Processo 04 (WINTER)**.
- `KPIGenerateMapCommandlet.h/.cpp` — *Commandlet* que importa os **15 `.fbx`** de `Assets3D/fbx/` para `/Game/Meshes/` e gera os dois mapas com a sala iluminada (**6 `ARectLight` de teto** + preenchimento frontal + `ASkyLight` + `APostProcessVolume` com exposição travada).
- `Assets3D/blender/generate_kpi_assets.py` — Script Blender 4.4 (`bpy`/`bmesh`) que gera os 15 assets 3D industriais e a cena master `Bancada_KPI_WiFi_Master.blend`.

## Documentação
- `REVISAO_FISICA_MATEMATICA.md` — Auditoria física/matemática do motor e registro das correções aplicadas.
- `REVISAO_PROJETO_E_DOCUMENTACAO.md` — Revisão de código × documentação e riscos do projeto.
- Seção completa no Obsidian: `Databook/Projetos/Bancada KPI Wi-Fi — Gêmeo Digital/` (notas `00` a `07`).

> **NDA:** o banco do SAM (`catalogo_samples.db`) **não fica neste repositório**. Ele vive em `D:\05_Code\_NDA_SAM\` e só os 6 perfis já anonimizados entram aqui, em `Config/DUT_Profiles_6Tiers.json`.
