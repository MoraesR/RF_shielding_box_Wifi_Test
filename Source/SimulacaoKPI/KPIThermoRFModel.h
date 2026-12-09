#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "KPISimTypes.h"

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
