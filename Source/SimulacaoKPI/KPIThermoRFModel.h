#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "KPISimTypes.h"

/**
 * The thermal network StepPhysics() assembles for one configuration: every heat source (W),
 * every conductance (W/K) and every heat capacity (J/K), in one place.
 *
 * StepPhysics() builds the four ODEs from this struct and from nothing else, which is what
 * lets an automation test re-derive the steady-state energy balance from exactly the numbers
 * the simulation used. Duplicating the constants in the test instead would only prove that
 * two copies of a literal agree; reading them from here actually checks the ODE assembly
 * (signs, pairing and the symmetry of the conductance matrix).
 */
struct FKPIThermalNetwork
{
	// Heat sources (W). Each watt belongs to exactly one node.
	float APHeatW = 0.0f;       // AP dissipation, into the box air
	float BoardHeatW = 0.0f;    // PMIC / charger IC losses, into the box air
	float SoCLoadW = 0.0f;      // SoC + memory + Wi-Fi front end, into the SoC node
	float ChargingHeatW = 0.0f; // cell I^2R, into the battery node

	// Conductances (W/K). Each appears with opposite signs in the two nodes it joins.
	float K_AirShell = 0.0f;
	float K_ShellAmbient = 0.0f;
	float K_FanMassFlow = 0.0f; // parallel air->room path, zero when the fans are off
	float K_SoCBox = 0.0f;
	float K_BatBox = 0.0f;
	float K_SoCBat = 0.0f;

	// Heat capacities (J/K).
	float AirThermalCap = 0.0f;
	float ShellThermalCap = 0.0f;
	float SoCThermalCap = 0.0f;
	float BatThermalCap = 0.0f;

	/** Total power injected into the system by all four sources (W). */
	float TotalHeatInputW() const { return APHeatW + BoardHeatW + SoCLoadW + ChargingHeatW; }
};

/**
 * Coupled Thermo-RF Physics & Android ThermalHAL Simulation Engine.
 * Models shield box greenhouse effect, USB PMIC charging heat, RF honeycomb ventilation,
 * near-field LNA saturation, USB 3.0 2.4 GHz EMI, programmable RvR attenuation,
 * 1GbE/2.5GbE backhaul caps, and Android ThermalHAL MIMO/TX-backoff throttling.
 */
class FKPIThermoRFModel
{
public:
	FKPIThermoRFModel();

	void Reset(const FKPIConfig& Config, bool bIncrementRun = true);

	/**
	 * Highest attenuation the automated RvR sweep reaches on this band (dB).
	 * The schedule is band-adaptive (section M3), so any UI text that announces the sweep range
	 * must read it from here instead of hardcoding a number that silently goes stale.
	 */
	static float GetRvRMaxAttenuationDB(EWiFiBand Band);

	/** The heat sources, conductances and capacities StepPhysics() is currently integrating. */
	FKPIThermalNetwork BuildThermalNetwork(const FKPIConfig& Config) const;

	/** Nominal room temperature plus this run's departure from it (K). The ODEs sink into this, not AmbientTempC. */
	float GetEffectiveAmbientC(const FKPIConfig& Config) const { return Config.AmbientTempC + AmbientOffsetC; }

	/**
	 * Advances simulation by DeltaRealSec * Config.TimeScale.
	 * A single frame can straddle more than one simulated second at high TimeScale, so every
	 * 1 Hz telemetry sample produced during the call is appended to OutNewSamples (never just
	 * the last one) and the count of appended samples is returned.
	 */
	int32 Step(float DeltaRealSec, FKPIConfig& InOutConfig, TArray<FKPITelemetrySample>& OutNewSamples);

	const FKPITelemetrySample& GetCurrentSample() const { return CurrentSample; }
	const TArray<FKPITelemetrySample>& GetHistory() const { return History; }
	// Time budget of the run, by Data Quality Gate verdict. The three always sum to the
	// number of 1 Hz samples emitted, which makes an accounting slip immediately visible.
	int32 GetConfoundedSeconds() const { return ConfoundedSeconds; }
	int32 GetValidSeconds() const { return ValidSeconds; }
	int32 GetGatedSeconds() const { return GatedSeconds; }
	int32 GetRunIndex() const { return RunIndex; }

private:
	void StepPhysics(float DtSim, FKPIConfig& InOutConfig);
	void EvaluateRFAndThroughput(const FKPIConfig& Config);

	/** Refreshes the per-second measurement noise. Called once per emitted 1 Hz sample, never per frame. */
	void DrawSampleNoise();

	float SimTimeSec = 0.0f;
	float SampleAccumSec = 0.0f;
	int32 EmittedSampleCount = 0;
	float RvRSweepTimerSec = 0.0f;
	int32 RvRStepIndex = 0;

	// Rate adaptation hysteresis state (Item 7)
	int32 CurrentMCSLevelDL = 8; // index into GMCSLevels (MCS11)
	int32 CurrentMCSLevelUL = 8;

	// Thermal state variables (Celsius) - Item 10 adds ShellTempC (two-node shield box)
	float BoxTempC = 25.0f;
	float ShellTempC = 24.5f;
	float BatteryTempC = 29.0f;
	float SoCTempC = 36.0f;

	// Gate & stats
	bool bInCooldown = false;
	int32 ConfoundedSeconds = 0;
	int32 ValidSeconds = 0;
	int32 GatedSeconds = 0;

	// --- Metrology: seeded run-to-run and sample-to-sample dispersion -----------------
	// Without these, two runs of the same configuration are bit-for-bit identical, every
	// variance component is identically zero, and %GRR cannot be computed at all.
	FRandomStream Rng;
	int32 RunIndex = 0;

	/** Drawn once per run: DUT/cable repositioning on the fixture (dB). Reproducibility term. */
	float FixtureOffsetDB = 0.0f;

	/** Drawn once per run: how far the lab sat from its nominal set point (K). */
	float AmbientOffsetC = 0.0f;

	/** Drawn once per emitted sample: jitter of the RSSI readout itself (dB). */
	float SampleRssiNoiseDB = 0.0f;

	/** Drawn once per emitted sample: iperf3 goodput scatter (aggregation, retransmissions). */
	float SampleThroughputMult = 1.0f;

	FKPITelemetrySample CurrentSample;
	TArray<FKPITelemetrySample> History;

	static constexpr int32 MaxHistoryPoints = 240;
};
