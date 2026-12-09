# Simulação KPI Wi-Fi — Gêmeo Digital Termo-RF (Unreal Engine 5.5)

Simulação 3D interativa em **Unreal Engine 5.5 (C++)** da bancada de testes **KPI Wi-Fi em DUTs Android** com *Shield Box*, modelagem acoplada de **efeito estufa / *thermal throttling* (`ThermalHAL`) / saturação *near-field* / curva RvR / ventilação *Honeycomb*** e exportação de telemetria a **1 Hz (CSV)** compatível com o pipeline **WINTER (LightGBM + SHAP)**.

## Como Executar
1. Abra `Simulacao_KPI_WiFi.uproject` na **Unreal Engine 5.5** (`D:\Epic\UE_5.5`).
2. Escolha o mapa em `Content/Maps/`:
   - **`L_Bancada_KPI_WiFi`** — Bancada individual no laboratório RF ampliado (`11,0 × 8,4 × 3,6 m`).
   - **`L_Laboratorio_AB_KPI_WiFi`** — **Teste A/B lado a lado**: `SetupA_Baseline` (AP dentro + carga USB + 1GbE) vs. `SetupB_Otimizado` (AP fora + VBUS off + Fans Honeycomb + Gate + 2.5GbE) com barra comparativa de ganho (`Δ Mbps`, `Δ °C`) no HUD e tecla **`[TAB]`** para alternar o foco entre A e B!
3. Pressione **Play (`Alt + P`)** para iniciar a simulação interativa.
   - A *Shield Box* usa **tampa transparente (`M_ShieldBox_GlassLid`)** quando fechada (para enxergar o interior e saber claramente que está vedada) e desaparece ao abrir com **`[X]`**.

## Controles Rápidos na Simulação
| Tecla | Ação |
| :---: | :--- |
| **`1`** | **Preset BASELINE (Setup Atual):** AP dentro da caixa (+26 W), carga USB ativa, USB 3.0 EMI, sem fans, backhaul 1GbE |
| **`2`** | **Preset FASE 1:** AP fora via SMA, VBUS cortado, *Gate* Térmico ($\le 33^\circ\text{C}$), *fixture* fixo |
| **`3`** | **Preset FASE 2:** + Ventoinhas *Honeycomb* externas + Atenuador calibrado + Backhaul 2.5GbE |
| **`4`** | **Preset FASE 3 / WINTER:** + Varredura RvR automática (`0 → 70 dB`) + coleta CSV 1 Hz |
| **`P`** | Mover AP entre **Dentro** e **Fora** da *Shield Box* |
| **`U`** | Ligar / Cortar **Carga USB (VBUS)** |
| **`F`** | Ligar / Desligar **Ventoinhas RF Honeycomb** |
| **`G`** | Ligar / Desligar **Gate Térmico Automático** |
| **`B`** | Alternar banda (**2.4 GHz / 5 GHz / 6 GHz**) |
| **`N`** | Alternar backhaul (**1GbE / 2.5GbE**) |
| **`Q` / `E`** | Diminuir / Aumentar **Atenuação RF** (`-5` / `+5 dB`) |
| **`V`** | Iniciar / Pausar **Varredura RvR Automática** |
| **`X`** | Abrir / Fechar tampa da *Shield Box* (modo inspeção) |
| **`T`** | Velocidade da simulação (**1x / 5x / 20x**) |
| **`C`** | Exportar CSV WINTER para `Saved/WINTER_Telemetry/` |
| **`R`** | Resetar e resfriar bancada |
| **`WASD` + Mouse** | Movimentação livre no laboratório (`Space`/`Ctrl` sobe/desce, `Shift` acelera, `M` libera/trava cursor) |
| **`TAB`** | Alternar foco entre **Setup A** e **Setup B** (no mapa A/B) |
| **`J` / `K`** | Trocar o **DUT ativo** entre os **6 perfis reais do SAM** (`Config/DUT_Profiles_6Tiers.json`: 2 Básicos, 2 Médios, 2 High) |

## Arquitetura C++ (`Source/SimulacaoKPI/`)
- `KPISimTypes.h` — Presets, enums (`EThermalHALStatus`, `EWiFiBand`) e structs de configuração/telemetria.
- `KPIThermoRFModel.h/.cpp` — Motor físico acoplado (ODEs de $T_{\text{box}}, T_{\text{bat}}, T_{\text{soc}}$, máquina de estados `ThermalHAL`, saturação *near-field*, EMI USB 3.0, RvR e backhaul).
- `KPIBenchActor.h/.cpp` — Bancada 3D procedural com mapa de calor dinâmico no DUT, AP articulado, fans *Honeycomb* giratórias, ondas RF e linhas de fluxo de ar/calor.
- `KPIHUD.h/.cpp` — Painel de telemetria em tempo real + gráfico rolante (Throughput × $T_{\text{bat}}$ × RSSI) + alertas metrológicos (`THERMAL_CONFOUNDED`).
- `KPICSVLogger.h/.cpp` — Exportador CSV 1 Hz pronto para **Processo 04 (WINTER)**.
- `KPIGenerateMapCommandlet.h/.cpp` — *Commandlet* que importa automaticamente os 11 `.fbx` de `Assets3D/fbx/` para `/Game/Meshes/` e gera `L_Bancada_KPI_WiFi.umap` com a sala de laboratório iluminada (4 `ARectLight` de teto + preenchimento frontal + `ASkyLight` + `APostProcessVolume`).
- `Assets3D/blender/generate_kpi_assets.py` — Script Blender 4.4 (`bpy`/`bmesh`) que gera os 11 assets 3D industriais e a cena master `Bancada_KPI_WiFi_Master.blend`.
