#include "KPIThermoRFModel.h"

namespace
{
	// §M3: Band-adaptive RvR sweep schedules so high-bandwidth 160 MHz bands concentrate points
	// across the active knee instead of wasting 3 of 8 points at zero throughput.
	const TArray<float> GRvRSteps40MHzDB  = { 0.0f, 10.0f, 20.0f, 28.0f, 36.0f, 44.0f, 52.0f, 60.0f };
	const TArray<float> GRvRSteps160MHzDB = { 0.0f, 10.0f, 20.0f, 26.0f, 32.0f, 38.0f, 44.0f, 50.0f };
	constexpr float GRvRStepDurationSec = 25.0f;

	const TArray<float>& GetRvRStepsForBand(EWiFiBand Band)
	{
		return (Band == EWiFiBand::Band_2_4GHz) ? GRvRSteps40MHzDB : GRvRSteps160MHzDB;
	}

	// Item 7: 802.11ax MCS table with rate-adaptation hysteresis (+/-1.2 dB) and smooth logistic PER.
	struct FMCSLevel
	{
		int32 MCS;
		float SNRMidDB;
		float RateFactor;
	};

	constexpr FMCSLevel GMCSLevels[] = {
		{  0,  5.0f, 0.05f },
		{  1,  9.0f, 0.12f },
		{  3, 14.0f, 0.26f },
		{  5, 18.0f, 0.42f },
		{  7, 22.0f, 0.56f },
		{  8, 26.0f, 0.68f },
		{  9, 30.0f, 0.80f },
		{ 10, 34.0f, 0.90f },
		{ 11, 38.0f, 1.00f }
	};
	constexpr int32 GNumMCSLevels = UE_ARRAY_COUNT(GMCSLevels);
	constexpr float GMCSHysteresisDB = 1.2f;
	constexpr float GPERSlopeDB = 1.35f;

	/**
	 * EIRP advantage of the AP over a handheld DUT, per chain (dB).
	 * The RF path itself is reciprocal, so the levels received at the two ends of the link
	 * differ only by the two transmit powers (plus antenna asymmetry, folded in here).
	 */
	constexpr float GAPTxAdvantageDB = 6.0f;

	/** Receiver input level above which the LNA starts compressing and EVM degrades (dBm). */
	constexpr float GSaturationOnsetDBm = -22.0f;

	// --- Metrology: dispersion budget -------------------------------------------------
	/** Run-to-run DUT/cable repositioning on the fixture, 1 sigma in dB. */
	constexpr float GFixtureSigmaFixedDB = 0.30f;
	constexpr float GFixtureSigmaLooseDB = 1.50f;
	/** Run-to-run departure of the lab from its nominal set point, 1 sigma in K. */
	constexpr float GAmbientSigmaC = 0.50f;
	/** Per-sample jitter of the RSSI readout, 1 sigma in dB. */
	constexpr float GRssiReadSigmaDB = 0.40f;
	/** Per-sample iperf3 goodput scatter, 1 sigma as a fraction of the mean. */
	constexpr float GThroughputSigmaFrac = 0.02f;

	/** Box-Muller normal deviate, truncated at +/-3 sigma so a tail draw never looks like a bug. */
	float DrawNormal(FRandomStream& Stream, float Sigma)
	{
		if (Sigma <= 0.0f)
		{
			return 0.0f;
		}
		const float U1 = FMath::Max(Stream.GetFraction(), KINDA_SMALL_NUMBER);
		const float U2 = Stream.GetFraction();
		const float Z = FMath::Sqrt(-2.0f * FMath::Loge(U1)) * FMath::Cos(2.0f * PI * U2);
		return Sigma * FMath::Clamp(Z, -3.0f, 3.0f);
	}

	/** One end of the link, seen from its receiver. */
	struct FKPILinkBudget
	{
		float RSSIDBm = -40.0f;
		float EffectiveSNRdB = 0.0f;
		int32 MCS = 0;
		float RateFactor = 0.0f;
		float SaturationPenalty = 1.0f;
		bool bSaturated = false;
	};

	/**
	 * Item 7: Rate adaptation with +/-1.2 dB hysteresis + smooth logistic PER roll-off.
	 * Eliminates sharp step cliffs at MCS boundaries so the RvR curve is smooth and differentiable for SHAP.
	 */
	void ResolveMCSWithHysteresisAndPER(float SNRdB, int32& InOutLevelIdx, int32& OutMCS, float& OutEffectiveRateFactor)
	{
		InOutLevelIdx = FMath::Clamp(InOutLevelIdx, 0, GNumMCSLevels - 1);

		// Step up only if SNR clears the next MCS threshold + hysteresis margin
		while (InOutLevelIdx + 1 < GNumMCSLevels && SNRdB >= GMCSLevels[InOutLevelIdx + 1].SNRMidDB + GMCSHysteresisDB)
		{
			++InOutLevelIdx;
		}
		// Step down only if SNR drops below current MCS threshold - hysteresis margin
		while (InOutLevelIdx > 0 && SNRdB < GMCSLevels[InOutLevelIdx].SNRMidDB - GMCSHysteresisDB)
		{
			--InOutLevelIdx;
		}

		const FMCSLevel& Cur = GMCSLevels[InOutLevelIdx];
		OutMCS = Cur.MCS;

		// Smooth logistic PER around the operating knee (Cur.SNRMidDB - 1.5 dB):
		//   PER = 1 / (1 + exp((SNR - knee) / s))  ->  PER -> 0 well above the knee, -> 1 well below it.
		const float KneeDB = Cur.SNRMidDB - 1.5f;
		const float Exponent = FMath::Clamp((SNRdB - KneeDB) / GPERSlopeDB, -30.0f, 30.0f);
		const float PER = 1.0f / (1.0f + FMath::Exp(Exponent));
		const float DeliveryFrac = FMath::Clamp(1.0f - PER, 0.0f, 1.0f);

		// Below 2 dB SNR the link loses sync completely
		OutEffectiveRateFactor = (SNRdB < 2.0f) ? 0.0f : (Cur.RateFactor * DeliveryFrac);
	}

	/** Receiver-side budget for one direction: thermal noise, LNA compression, then MCS + PER selection. */
	FKPILinkBudget EvaluateLink(float RxLevelDBm, float NoiseFloorDBm, int32& InOutMCSLevelIdx)
	{
		FKPILinkBudget Out;
		Out.RSSIDBm = FMath::Clamp(RxLevelDBm, -95.0f, -8.0f);
		Out.EffectiveSNRdB = Out.RSSIDBm - NoiseFloorDBm;
		Out.bSaturated = (Out.RSSIDBm > GSaturationOnsetDBm);

		// LNA saturation degrades EVM -> lowers sustainable QAM order
		if (Out.bSaturated)
		{
			const float ExcessDB = FMath::Clamp(Out.RSSIDBm - GSaturationOnsetDBm, 0.0f, 14.0f);
			Out.SaturationPenalty = FMath::Clamp(1.0f - ExcessDB * 0.025f, 0.72f, 1.0f);
			Out.EffectiveSNRdB -= ExcessDB * 1.2f;
		}

		ResolveMCSWithHysteresisAndPER(Out.EffectiveSNRdB, InOutMCSLevelIdx, Out.MCS, Out.RateFactor);
		return Out;
	}
}

FKPIThermalNetwork FKPIThermoRFModel::BuildThermalNetwork(const FKPIConfig& Config) const
{
	const FKPIDUTProfile& DUT = Config.ActiveDUT;
	FKPIThermalNetwork Net;

	// DUT power budget for a sustained iperf3 session with the screen off. Every watt is
	// assigned to exactly one node - this is where the old model double-counted the DUT.
	//   SoCLoadW       SoC + memory + Wi-Fi front end, on the hot side of the PCB
	//   BoardHeatW     PMIC / charger IC losses, dissipated on the PCB straight into the box air
	//   ChargingHeatW  cell I^2R inside the pack itself
	Net.APHeatW       = Config.bAPInsideBox ? 26.0f : 0.0f;
	Net.SoCLoadW      = bInCooldown ? 0.8f : (DUT.SoCLoadW * DUT.DVTThermalPenalty);
	Net.BoardHeatW    = Config.bUSBChargingActive ? DUT.BoardPMICW : 0.0f;
	Net.ChargingHeatW = Config.bUSBChargingActive ? DUT.ChargingCellW : 0.0f;

	// Conductances (W/K) - Item 10: Two-node Shield Box (Inner Air + Aluminium Shell).
	// Series path Air -> Foam -> Shell (2.25 W/K) -> Room (8.50 W/K) gives K_eq = 1.779 W/K sealed.
	// Honeycomb fans add a parallel mass-flow path Air -> Room (3.02 W/K) -> K_eq = 4.80 W/K.
	Net.K_AirShell     = 2.250f;
	Net.K_ShellAmbient = 8.500f;
	Net.K_FanMassFlow  = Config.bHoneycombFansEnabled ? 3.020f : 0.0f;
	Net.K_SoCBox       = Config.bHoneycombFansEnabled ? 0.133f : 0.083f; // R_ja ~ 9 K/W sealed
	Net.K_BatBox       = Config.bHoneycombFansEnabled ? 0.375f : 0.250f;
	Net.K_SoCBat       = 0.030f; // midframe path, far weaker than each node's path to air

	// Heat capacities (J/K) - two distinct box time constants (fast air ~2.5 min, slow shell ~10 min).
	Net.AirThermalCap   = 350.0f;
	Net.ShellThermalCap = 4800.0f;
	Net.SoCThermalCap   = FMath::Max(10.0f, DUT.SoCCapJK);
	Net.BatThermalCap   = FMath::Max(20.0f, DUT.BatCapJK);

	return Net;
}

float FKPIThermoRFModel::GetRvRMaxAttenuationDB(EWiFiBand Band)
{
	const TArray<float>& Steps = GetRvRStepsForBand(Band);
	return Steps.Num() > 0 ? Steps.Last() : 0.0f;
}

FKPIThermoRFModel::FKPIThermoRFModel()
{
	// R1: Initialize default state without incrementing RunIndex so the first real BeginPlay() run is #1.
	FKPIConfig DefaultCfg;
	Reset(DefaultCfg, false);
}

void FKPIThermoRFModel::DrawSampleNoise()
{
	SampleRssiNoiseDB = DrawNormal(Rng, GRssiReadSigmaDB);
	SampleThroughputMult = FMath::Max(0.0f, 1.0f + DrawNormal(Rng, GThroughputSigmaFrac));
}

void FKPIThermoRFModel::Reset(const FKPIConfig& Config, bool bIncrementRun)
{
	SimTimeSec = 0.0f;
	SampleAccumSec = 0.0f;
	EmittedSampleCount = 0;
	RvRSweepTimerSec = 0.0f;
	RvRStepIndex = 0;
	CurrentMCSLevelDL = GNumMCSLevels - 1;
	CurrentMCSLevelUL = GNumMCSLevels - 1;

	// Every Reset starts a new replicate. Seeding from (BaseSeed, RunIndex) keeps each run
	// exactly reproducible while making consecutive runs genuinely different - the two
	// properties a Gage R&R study needs at the same time.
	if (bIncrementRun)
	{
		++RunIndex;
	}
	Rng.Initialize(Config.BaseSeed * 7919 + RunIndex);

	// Reproducibility terms: drawn once, held for the whole run.
	FixtureOffsetDB = DrawNormal(Rng, Config.bFixedFixture ? GFixtureSigmaFixedDB : GFixtureSigmaLooseDB);
	AmbientOffsetC = DrawNormal(Rng, GAmbientSigmaC);
	DrawSampleNoise();

	// Start the four thermal nodes relative to the ambient, not at hardcoded temperatures.
	const float StartAmbientC = Config.AmbientTempC + AmbientOffsetC;
	BoxTempC = StartAmbientC + 1.0f;
	ShellTempC = StartAmbientC + 0.5f;
	BatteryTempC = StartAmbientC + 5.0f;
	SoCTempC = StartAmbientC + 12.0f;
	bInCooldown = false;
	ConfoundedSeconds = 0;
	ValidSeconds = 0;
	GatedSeconds = 0;

	History.Reset();
	EvaluateRFAndThroughput(Config);
	History.Add(CurrentSample);
}

int32 FKPIThermoRFModel::Step(float DeltaRealSec, FKPIConfig& InOutConfig, TArray<FKPITelemetrySample>& OutNewSamples)
{
	const float DtSimTotal = FMath::Clamp(DeltaRealSec, 0.0f, 0.1f) * FMath::Clamp(InOutConfig.TimeScale, 0.5f, 30.0f);

	// Sub-step for ODE stability
	const int32 SubSteps = FMath::Max(1, FMath::CeilToInt(DtSimTotal / 0.25f));
	const float SubDt = DtSimTotal / static_cast<float>(SubSteps);

	int32 NumProduced = 0;

	for (int32 i = 0; i < SubSteps; ++i)
	{
		StepPhysics(SubDt, InOutConfig);
		SimTimeSec += SubDt;
		SampleAccumSec += SubDt;

		// while, not if: emit EVERY simulated second crossed in this frame so the CSV
		// stays a true 1 Hz series regardless of frame rate or TimeScale.
		while (SampleAccumSec >= 1.0f)
		{
			SampleAccumSec -= 1.0f;
			++EmittedSampleCount;
			// New measurement instant: redraw the per-sample noise, then evaluate. The live
			// refresh after the loop reuses these same draws, so the HUD does not flicker at
			// frame rate and shows exactly the value that was logged.
			DrawSampleNoise();
			EvaluateRFAndThroughput(InOutConfig);
			// R4: Stamp exact integer 1 Hz sample time so CSV timestamps are clean 1.0, 2.0, 3.0...
			CurrentSample.SimTimeSec = static_cast<float>(EmittedSampleCount);

			// Exactly one bucket per emitted sample, so the three always sum to the run length.
			switch (CurrentSample.SampleQuality)
			{
			case EKPISampleQuality::Valid:             ++ValidSeconds;      break;
			case EKPISampleQuality::ThermalConfounded: ++ConfoundedSeconds; break;
			case EKPISampleQuality::Gated:             ++GatedSeconds;      break;
			}

			History.Add(CurrentSample);
			if (History.Num() > MaxHistoryPoints)
			{
				History.RemoveAt(0);
			}

			OutNewSamples.Add(CurrentSample);
			++NumProduced;
		}
	}

	// Keep live sample fresh for smooth 60 FPS visuals
	EvaluateRFAndThroughput(InOutConfig);
	return NumProduced;
}

void FKPIThermoRFModel::StepPhysics(float DtSim, FKPIConfig& InOutConfig)
{
	// Automated RvR sweep (only when AP is external) - §M3 band-adaptive schedule
	if (InOutConfig.bAutoRvRSweep && !InOutConfig.bAPInsideBox && !bInCooldown)
	{
		const TArray<float>& Steps = GetRvRStepsForBand(InOutConfig.Band);
		RvRSweepTimerSec += DtSim;
		if (RvRSweepTimerSec >= GRvRStepDurationSec)
		{
			RvRSweepTimerSec = 0.0f;
			RvRStepIndex = (RvRStepIndex + 1) % Steps.Num();
		}
		InOutConfig.AttenuationDB = Steps[RvRStepIndex % Steps.Num()];
	}

	// Thermal Gate hysteresis (pause at >= 41.0 C or MODERATE, resume at <= 33.0 C)
	if (InOutConfig.bThermalGateEnabled)
	{
		if (!bInCooldown && (BatteryTempC >= 41.0f || SoCTempC >= 72.0f))
		{
			bInCooldown = true;
		}
		else if (bInCooldown && BatteryTempC <= 33.0f && SoCTempC <= 50.0f)
		{
			bInCooldown = false;
		}
	}
	else
	{
		bInCooldown = false;
	}

	// --- Coupled thermal network (energy-conserving) -------------------------------------
	// Three lumped nodes solved as a proper RC network: every conductance appears with
	// OPPOSITE signs in the two nodes it joins, so the conductance matrix is symmetric and
	// no heat is created or destroyed. The SoC and the battery have no path to the room
	// except through the box air, so at steady state this identity must hold:
	//
	//     K_ShellAmbient*(T_shell - T_amb) + K_Fan*(T_box - T_amb)  ==  Q_AP + Q_board + Q_soc + Q_chg
	//
	// It is the cheapest regression check available on this model, and it runs on every build:
	// Simulacao.KPI.Fisica.ConservacaoDeEnergia (Tests/KPIThermoRFModelTest.cpp). Measured
	// residual at steady state is ~2e-2 W on 32.3 W injected (0.07%), which is the float
	// round-off floor of the 4800 J/K shell node, not a modelling error.
	//
	// The sealed box is physically a two-node system: inner air -> absorber foam -> aluminium
	// shell -> room. The shell sits within ~2 K of the room (1.84 m2 of outer area), so the
	// dominant resistance is the air-to-shell path through the foam, lumped here into a single
	// air-side conductance. Honeycomb fans add a PARALLEL mass-flow path air->room directly
	// (m_dot * c_p ~ 3 W/K for ~3 L/s through the vents), short-circuiting the foam.
	if (InOutConfig.bXRayLid)
	{
		// Note: X-Ray is visual inspection mode; lid remains physically sealed in physics!
	}

	// Every heat source, conductance and capacity comes from one place, so a test can re-derive
	// the energy balance from the same numbers the integration used.
	const FKPIThermalNetwork Net = BuildThermalNetwork(InOutConfig);

	// Shared flows evaluated once from CURRENT state (symmetric conductance matrix -> exact 1st Law conservation).
	const float QSoCToBox       = Net.K_SoCBox * (SoCTempC - BoxTempC);
	const float QBatToBox       = Net.K_BatBox * (BatteryTempC - BoxTempC);
	const float QSoCToBat       = Net.K_SoCBat * (SoCTempC - BatteryTempC);
	const float QAirToShell     = Net.K_AirShell * (BoxTempC - ShellTempC);

	// The lab never sits exactly on its set point; AmbientOffsetC is this run's departure from it.
	const float EffectiveAmbientC = GetEffectiveAmbientC(InOutConfig);
	const float QFanToAmbient   = Net.K_FanMassFlow * (BoxTempC - EffectiveAmbientC);
	const float QShellToAmbient = Net.K_ShellAmbient * (ShellTempC - EffectiveAmbientC);

	const float dTBox   = (Net.APHeatW + Net.BoardHeatW + QSoCToBox + QBatToBox - QAirToShell - QFanToAmbient) / Net.AirThermalCap;
	const float dTShell = (QAirToShell - QShellToAmbient) / Net.ShellThermalCap;
	const float dTSoC   = (Net.SoCLoadW - QSoCToBox - QSoCToBat) / Net.SoCThermalCap;
	const float dTBat   = (Net.ChargingHeatW + QSoCToBat - QBatToBox) / Net.BatThermalCap;

	// Bounds are numerical guards only - the operating points sit well under them.
	BoxTempC     = FMath::Clamp(BoxTempC + dTBox * DtSim, EffectiveAmbientC, 85.0f);
	ShellTempC   = FMath::Clamp(ShellTempC + dTShell * DtSim, EffectiveAmbientC, 75.0f);
	SoCTempC     = FMath::Clamp(SoCTempC + dTSoC * DtSim, EffectiveAmbientC, 115.0f);
	BatteryTempC = FMath::Clamp(BatteryTempC + dTBat * DtSim, EffectiveAmbientC, 70.0f);
}

void FKPIThermoRFModel::EvaluateRFAndThroughput(const FKPIConfig& Config)
{
	CurrentSample.RunIndex = RunIndex;
	CurrentSample.SimTimeSec = SimTimeSec;
	CurrentSample.BoxTempC = BoxTempC;
	CurrentSample.ShellTempC = ShellTempC;
	CurrentSample.BatteryTempC = BatteryTempC;
	CurrentSample.SoCTempC = SoCTempC;
	CurrentSample.AttenuationDB = Config.bAPInsideBox ? 0.0f : Config.AttenuationDB;
	CurrentSample.bInCooldown = bInCooldown;

	// Android ThermalHAL State Machine
	EThermalHALStatus Status = EThermalHALStatus::NONE;
	if (BatteryTempC >= 48.0f || SoCTempC >= 89.0f)
	{
		Status = EThermalHALStatus::CRITICAL;
	}
	else if (BatteryTempC >= 45.0f || SoCTempC >= 82.0f)
	{
		Status = EThermalHALStatus::SEVERE;
	}
	else if (BatteryTempC >= 41.5f || SoCTempC >= 73.0f)
	{
		Status = EThermalHALStatus::MODERATE;
	}
	else if (BatteryTempC >= 38.0f || SoCTempC >= 65.0f)
	{
		Status = EThermalHALStatus::LIGHT;
	}
	CurrentSample.ThermalStatus = Status;

	// Thermal mitigations: TX Power Backoff & MIMO fallback
	float ThermalTxBackoffDB = 0.0f;
	float ThermalDutyMult = 1.0f;
	int32 NSS = 2;

	switch (Status)
	{
	case EThermalHALStatus::NONE:
		break;
	case EThermalHALStatus::LIGHT:
		ThermalTxBackoffDB = 1.0f;
		ThermalDutyMult = 0.90f;
		break;
	case EThermalHALStatus::MODERATE:
		ThermalTxBackoffDB = 4.0f;
		ThermalDutyMult = 0.78f;
		NSS = 1; // MIMO 2x2 -> 1x1 fallback
		break;
	case EThermalHALStatus::SEVERE:
		ThermalTxBackoffDB = 7.0f;
		ThermalDutyMult = 0.48f;
		NSS = 1;
		break;
	case EThermalHALStatus::CRITICAL:
		ThermalTxBackoffDB = 12.0f;
		ThermalDutyMult = 0.15f;
		NSS = 1;
		break;
	}
	const FKPIDUTProfile& DUT = Config.ActiveDUT;
	NSS = FMath::Min(NSS, FMath::Clamp(DUT.MaxNSS, 1, 2));
	CurrentSample.NSS = NSS;

	// RF level dispersion. A DUT bolted to a fixture on a conducted path has NO slow ripple
	// within a run: the multipath of a fixed position is static. The variability is
	// BETWEEN runs (how the DUT and the cables were mounted this time, FixtureOffsetDB,
	// whose sigma is what bFixedFixture actually buys) plus the per-second jitter of the
	// RSSI readout itself (SampleRssiNoiseDB).
	const float RippleDB = FixtureOffsetDB + SampleRssiNoiseDB;

	float BandPathLossOffset = 0.0f;
	float MaxPhyMbps = DUT.MaxGoodput5GHzMbps;
	switch (Config.Band)
	{
	case EWiFiBand::Band_2_4GHz:
		BandPathLossOffset = -4.0f;
		MaxPhyMbps = (DUT.MaxNSS == 1) ? 170.0f : 320.0f;
		break;
	case EWiFiBand::Band_5GHz:
		BandPathLossOffset = 0.0f;
		MaxPhyMbps = DUT.MaxGoodput5GHzMbps;
		break;
	case EWiFiBand::Band_6GHz:
		BandPathLossOffset = 3.5f;
		MaxPhyMbps = DUT.bSupports6GHz ? DUT.MaxGoodput6GHzMbps : 0.0f;
		break;
	}

	// --- Downlink (AP -> DUT) -----------------------------------------------------------
	// This is the RSSI the DUT reports through ADB. It depends only on the AP's transmit
	// power and on the path: the DUT's own ThermalHAL TX backoff cannot change the level
	// arriving at the DUT's antenna. Keeping the two independent is precisely what lets a
	// thermal collapse be told apart from an RF collapse - throughput falls while RSSI
	// stays flat - which is the metrological signature this bench exists to measure.
	float RSSIDownlink;
	if (Config.bAPInsideBox)
	{
		// AP and DUT centimeters apart inside metal box: severe near-field saturation
		RSSIDownlink = -14.5f - BandPathLossOffset * 0.4f + RippleDB * 0.6f;
	}
	else
	{
		// Calibrated SMA + Coax + Programmable Attenuator path
		RSSIDownlink = -36.0f - BandPathLossOffset - Config.AttenuationDB + RippleDB;
	}

	// --- Uplink (DUT -> AP) -------------------------------------------------------------
	// The path is reciprocal, so the level reaching the AP differs from the downlink level
	// only by the two transmit powers - and THAT is where the TX power backoff belongs.
	const float RSSIUplink = RSSIDownlink - GAPTxAdvantageDB - ThermalTxBackoffDB;

	// Thermal noise floor scales with the occupied bandwidth:
	//   N[dBm] = -174 dBm/Hz + 10*log10(B[Hz]) + NF
	// -> -92 dBm at 40 MHz (2.4 GHz) but -86 dBm at 160 MHz (5 / 6 GHz).
	// A fixed -92 dBm would make the wide-bandwidth bands 6 dB optimistic across the whole RvR curve.
	constexpr float NoiseFigureDB = 6.0f;
	const float EffectiveBwMHz = (Config.Band == EWiFiBand::Band_2_4GHz)
		? 40.0f
		: FMath::Min(KPIHelpers::BandBandwidthMHz(Config.Band), FMath::Max(20.0f, DUT.MaxBandwidthMHz));
	const float BandwidthHz = EffectiveBwMHz * 1.0e6f;
	float NoiseFloorDBm = -174.0f + 10.0f * FMath::LogX(10.0f, BandwidthHz) + NoiseFigureDB;
	if (Config.Band == EWiFiBand::Band_2_4GHz && Config.bUSB3Interference)
	{
		NoiseFloorDBm += 11.0f; // USB 3.0 broadband 2.4 GHz interference
	}

	const FKPILinkBudget Downlink = EvaluateLink(RSSIDownlink, NoiseFloorDBm, CurrentMCSLevelDL);
	const FKPILinkBudget Uplink = EvaluateLink(RSSIUplink, NoiseFloorDBm, CurrentMCSLevelUL);

	CurrentSample.RSSIDBm = Downlink.RSSIDBm;
	CurrentSample.RSSIUplinkDBm = Uplink.RSSIDBm;
	CurrentSample.ThermalTxBackoffDB = ThermalTxBackoffDB;
	// It is the DUT's own receiver whose compression corrupts the measurement.
	CurrentSample.bNearFieldSaturated = Downlink.bSaturated;

	if (bInCooldown)
	{
		// The bench paused traffic: there is no throughput measurement here at all. Labelling
		// this GATED - instead of leaving a SEVERE row carrying throughput 0 and
		// thermal_confounded = 0, as the model used to - keeps a zero that was never measured
		// out of the training set. The ThermalHAL status stays reported: the device really is hot.
		CurrentSample.ThroughputMbps = 0.0f;
		CurrentSample.ThroughputULMbps = 0.0f;
		CurrentSample.MCSIndex = 0;
		CurrentSample.MCSIndexUL = 0;
		CurrentSample.SampleQuality = EKPISampleQuality::Gated;
		CurrentSample.bThermalConfounded = false;
		CurrentSample.bBackhaulCapped = false;
		return;
	}

	CurrentSample.MCSIndex = Downlink.MCS;
	CurrentSample.MCSIndexUL = Uplink.MCS;

	// MIMO fallback (only applies to 2x2-capable DUTs) and CPU duty throttling hit both directions alike.
	const float MIMOScale = (DUT.MaxNSS == 2 && NSS == 1) ? 0.52f : 1.0f;
	const float CommonScaleMbps = MaxPhyMbps * MIMOScale * ThermalDutyMult;
	// SampleThroughputMult is the repeatability term: an iperf3 interval never repeats
	// exactly (A-MPDU aggregation, retransmissions, scheduler jitter). It is applied BEFORE
	// the backhaul cap, so a run pinned against a hard bottleneck correctly stops scattering.
	float ThroughputDL = CommonScaleMbps * Downlink.RateFactor * Downlink.SaturationPenalty * SampleThroughputMult;
	float ThroughputUL = CommonScaleMbps * Uplink.RateFactor * Uplink.SaturationPenalty * SampleThroughputMult;

	// Backhaul cap: 1GbE (~940 Mbps) vs 2.5GbE (~2350 Mbps). The LAN segment is shared.
	const float BackhaulCap = Config.bUse25GbEBackhaul ? 2350.0f : 940.0f;
	CurrentSample.bBackhaulCapped = (ThroughputDL > BackhaulCap) || (ThroughputUL > BackhaulCap);
	ThroughputDL = FMath::Min(ThroughputDL, BackhaulCap);
	ThroughputUL = FMath::Min(ThroughputUL, BackhaulCap);

	CurrentSample.ThroughputMbps = FMath::Max(0.0f, ThroughputDL);
	CurrentSample.ThroughputULMbps = FMath::Max(0.0f, ThroughputUL);

	// Data Quality Gate. Traffic is running here, so the throughput is a real measurement -
	// the question is only whether thermal mitigation, rather than the RF level, explains it.
	CurrentSample.SampleQuality = (Status >= EThermalHALStatus::MODERATE)
		? EKPISampleQuality::ThermalConfounded
		: EKPISampleQuality::Valid;
	CurrentSample.bThermalConfounded = (CurrentSample.SampleQuality == EKPISampleQuality::ThermalConfounded);
}
