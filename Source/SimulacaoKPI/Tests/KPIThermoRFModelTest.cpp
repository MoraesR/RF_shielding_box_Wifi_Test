#include "Misc/AutomationTest.h"
#include "KPIThermoRFModel.h"
#include "KPISimTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Regression tests for the invariants FKPIThermoRFModel documents about itself.
 *
 * REVISAO_FISICA_MATEMATICA.md verified these by reimplementing the model outside the
 * project. That check could not be repeated after a retune, so a sign flip in the
 * conductance matrix or a miscounted sample would have landed silently. These run inside
 * the engine against the real model.
 *
 *   Automation RunTests Simulacao.KPI
 */
namespace KPITestHelpers
{
	/** One editor frame at the hard ceiling of Step()'s TimeScale clamp: 0.1 s * 30 = 3 simulated seconds. */
	constexpr float FrameRealSec = 0.1f;
	constexpr float FrameSimSec = 3.0f;

	/** Advances the model by at least SimSeconds and returns how many 1 Hz samples it emitted. */
	int32 RunFor(FKPIThermoRFModel& Model, FKPIConfig& Config, float SimSeconds)
	{
		const int32 NumFrames = FMath::CeilToInt(SimSeconds / FrameSimSec);
		TArray<FKPITelemetrySample> Batch;
		int32 Total = 0;
		for (int32 i = 0; i < NumFrames; ++i)
		{
			Batch.Reset();
			Total += Model.Step(FrameRealSec, Config, Batch);
		}
		return Total;
	}

	/** Long enough to leave the slowest mode (the 4800 J/K shell, tau ~ 565 s) ~28 time constants behind. */
	constexpr float SteadyStateSec = 20000.0f;
}

// ---------------------------------------------------------------------------------------
// 1. First Law: at steady state, every watt injected leaves through the shell and the fans.
// ---------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FKPIEnergyConservationTest,
	"Simulacao.KPI.Fisica.ConservacaoDeEnergia",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKPIEnergyConservationTest::RunTest(const FString& Parameters)
{
	// The air, SoC and battery nodes have no path to the room except through the shell and,
	// when the fans run, the parallel mass-flow path. So once the transient has died:
	//
	//     P_AP + P_board + P_soc + P_chg  ==  K_ShellAmbient*(T_shell - T_amb) + K_Fan*(T_box - T_amb)
	//
	// Any term that enters one node without leaving another breaks this identity immediately.
	struct FCase
	{
		const TCHAR* Name;
		bool bAPInside;
		bool bFans;
		bool bCharging;
	};

	const FCase Cases[] = {
		{ TEXT("Baseline selada (AP dentro, VBUS on)"), true,  false, true  },
		{ TEXT("Fase 2 (AP fora, fans ligadas)"),       false, true,  false },
		{ TEXT("AP fora, selada, VBUS on"),             false, false, true  },
		{ TEXT("AP dentro com fans"),                   true,  true,  true  },
	};

	// The integrator stalls when a temperature increment falls below half an ULP of a float.
	// On the 4800 J/K shell node that floor is worth roughly 0.02 W, so a tolerance tighter
	// than that would fail on arithmetic, not on physics. An assembly error is worth watts.
	constexpr float ToleranceW = 0.05f;

	for (const FCase& Case : Cases)
	{
		FKPIConfig Config;
		Config.ActivePreset = EKPIPreset::Custom;
		Config.bAPInsideBox = Case.bAPInside;
		Config.bHoneycombFansEnabled = Case.bFans;
		Config.bUSBChargingActive = Case.bCharging;
		Config.bThermalGateEnabled = false; // the gate would make the SoC power time-varying
		Config.bAutoRvRSweep = false;
		Config.TimeScale = 30.0f;
		Config.AmbientTempC = 24.0f;

		FKPIThermoRFModel Model;
		Model.Reset(Config);
		KPITestHelpers::RunFor(Model, Config, KPITestHelpers::SteadyStateSec);

		const FKPIThermalNetwork Net = Model.BuildThermalNetwork(Config);
		const FKPITelemetrySample& S = Model.GetCurrentSample();
		const float AmbientC = Model.GetEffectiveAmbientC(Config);

		const float HeatInW = Net.TotalHeatInputW();
		const float HeatOutW = Net.K_ShellAmbient * (S.ShellTempC - AmbientC)
			+ Net.K_FanMassFlow * (S.BoxTempC - AmbientC);
		const float ResidualW = HeatInW - HeatOutW;

		AddInfo(FString::Printf(
			TEXT("%s: entra %.4f W, sai %.4f W, residuo %.3e W | Tbox=%.2f Tshell=%.2f Tsoc=%.2f Tbat=%.2f"),
			Case.Name, HeatInW, HeatOutW, ResidualW, S.BoxTempC, S.ShellTempC, S.SoCTempC, S.BatteryTempC));

		TestTrue(
			FString::Printf(TEXT("[%s] residuo da 1a Lei (%.3e W) deve ficar abaixo de %.3f W"),
				Case.Name, ResidualW, ToleranceW),
			FMath::Abs(ResidualW) < ToleranceW);

		// A node pinned against a numerical guard would satisfy the balance for the wrong
		// reason, so make sure none of them is sitting on a clamp.
		TestTrue(FString::Printf(TEXT("[%s] Tsoc (%.1f C) deve estar longe do clamp de 115 C"), Case.Name, S.SoCTempC),
			S.SoCTempC < 110.0f);
		TestTrue(FString::Printf(TEXT("[%s] Tbat (%.1f C) deve estar longe do clamp de 70 C"), Case.Name, S.BatteryTempC),
			S.BatteryTempC < 68.0f);
	}

	return true;
}

// ---------------------------------------------------------------------------------------
// 2. Data Quality Gate: the three buckets account for every emitted sample, exactly once.
// ---------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FKPISampleBudgetTest,
	"Simulacao.KPI.Telemetria.OrcamentoDeAmostras",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKPISampleBudgetTest::RunTest(const FString& Parameters)
{
	// VALID + THERMAL_CONFOUNDED + GATED must sum to the run length. If they drift apart,
	// either a sample was classified twice or a second went unlabelled - and the CSV handed
	// to WINTER would no longer be a complete 1 Hz series.
	//
	// The two verdicts need two different runs to appear. The gate trips just BELOW the
	// ThermalHAL thresholds (41.0 / 72.0 against 41.5 / 73.0), so when it is armed the bench
	// pauses before the device ever reports MODERATE and THERMAL_CONFOUNDED stays empty by
	// construction. Turning the gate off is what lets the confounded zone be reached - which
	// is exactly the trade the bench exists to make visible.
	struct FCase
	{
		const TCHAR* Name;
		bool bGate;
	};

	const FCase Cases[] = {
		{ TEXT("Baseline com gate ARMADO"),    true  },
		{ TEXT("Baseline com gate DESLIGADO"), false },
	};

	int32 TotalConfounded = 0;
	int32 TotalGated = 0;

	for (const FCase& Case : Cases)
	{
		FKPIConfig Config;
		Config.ApplyPreset(EKPIPreset::Baseline);
		Config.bThermalGateEnabled = Case.bGate;
		Config.TimeScale = 30.0f;
		Config.AmbientTempC = 24.0f;

		FKPIThermoRFModel Model;
		Model.Reset(Config);

		const int32 Emitted = KPITestHelpers::RunFor(Model, Config, 3600.0f);
		const int32 Valid = Model.GetValidSeconds();
		const int32 Confounded = Model.GetConfoundedSeconds();
		const int32 Gated = Model.GetGatedSeconds();

		AddInfo(FString::Printf(TEXT("%s: %d amostras | VALID=%d CONFOUNDED=%d GATED=%d"),
			Case.Name, Emitted, Valid, Confounded, Gated));

		TestEqual(
			FString::Printf(TEXT("[%s] VALID + CONFOUNDED + GATED deve igualar as amostras emitidas"), Case.Name),
			Valid + Confounded + Gated, Emitted);

		TestTrue(FString::Printf(TEXT("[%s] a rodada precisa emitir amostras"), Case.Name), Emitted > 3000);

		TotalConfounded += Confounded;
		TotalGated += Gated;
	}

	// Across the two runs every bucket must have been exercised, otherwise the identity above
	// could hold trivially with empty buckets on both sides.
	TestTrue(TEXT("Com o gate armado a bancada deve pausar e produzir amostras GATED"), TotalGated > 0);
	TestTrue(TEXT("Com o gate desligado a Baseline deve produzir amostras THERMAL_CONFOUNDED"), TotalConfounded > 0);

	return true;
}

// ---------------------------------------------------------------------------------------
// 3. Metrological signature: thermal TX backoff moves the uplink only, never the downlink.
// ---------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FKPIDownlinkIndependenceTest,
	"Simulacao.KPI.RF.IndependenciaDoDownlink",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKPIDownlinkIndependenceTest::RunTest(const FString& Parameters)
{
	// This is the whole reason the bench exists: throughput collapsing while the downlink
	// RSSI stays flat is what tells a thermal failure apart from an RF one, and it is the
	// pair of orthogonal columns SHAP needs. If the backoff ever leaked into the downlink,
	// the dataset would lose that separation without any other symptom.
	FKPIConfig Config;
	Config.ApplyPreset(EKPIPreset::Baseline); // AP inside: heats fast, attenuation pinned at 0
	Config.bThermalGateEnabled = false;       // keep traffic running so every sample is measured
	Config.TimeScale = 30.0f;
	Config.AmbientTempC = 24.0f;

	FKPIThermoRFModel Model;
	Model.Reset(Config);

	const int32 NumFrames = FMath::CeilToInt(2400.0f / KPITestHelpers::FrameSimSec);
	TArray<FKPITelemetrySample> Batch;

	float MinRssiDL = TNumericLimits<float>::Max();
	float MaxRssiDL = TNumericLimits<float>::Lowest();
	float MinRssiUL = TNumericLimits<float>::Max();
	float MaxRssiUL = TNumericLimits<float>::Lowest();
	float MaxBackoffDB = 0.0f;
	int32 Counted = 0;

	for (int32 i = 0; i < NumFrames; ++i)
	{
		Batch.Reset();
		Model.Step(KPITestHelpers::FrameRealSec, Config, Batch);
		for (const FKPITelemetrySample& S : Batch)
		{
			MinRssiDL = FMath::Min(MinRssiDL, S.RSSIDBm);
			MaxRssiDL = FMath::Max(MaxRssiDL, S.RSSIDBm);
			MinRssiUL = FMath::Min(MinRssiUL, S.RSSIUplinkDBm);
			MaxRssiUL = FMath::Max(MaxRssiUL, S.RSSIUplinkDBm);
			MaxBackoffDB = FMath::Max(MaxBackoffDB, S.ThermalTxBackoffDB);
			++Counted;
		}
	}

	const float SpreadDL = MaxRssiDL - MinRssiDL;
	const float SpreadUL = MaxRssiUL - MinRssiUL;

	AddInfo(FString::Printf(
		TEXT("%d amostras | backoff maximo %.1f dB | dispersao RSSI DL %.2f dB, UL %.2f dB"),
		Counted, MaxBackoffDB, SpreadDL, SpreadUL));

	TestTrue(TEXT("A rodada precisa atingir throttling para o teste significar algo"), MaxBackoffDB >= 4.0f);

	// With the AP inside, the downlink level is a constant plus 0.6 * (per-run fixture offset
	// + per-sample readout jitter). The fixture term is drawn once and held, and the jitter is
	// truncated at 3 sigma = 1.2 dB, so the whole run can only span 2 * 0.6 * 1.2 = 1.44 dB.
	constexpr float MaxDLSpreadDB = 1.44f + KINDA_SMALL_NUMBER;
	TestTrue(
		FString::Printf(TEXT("RSSI de downlink (dispersao %.2f dB) nao pode carregar o backoff termico"),
			SpreadDL),
		SpreadDL <= MaxDLSpreadDB);

	// The uplink, by contrast, must carry the full backoff excursion.
	TestTrue(
		FString::Printf(TEXT("RSSI de uplink (dispersao %.2f dB) deve seguir o backoff de %.1f dB"),
			SpreadUL, MaxBackoffDB),
		SpreadUL >= MaxBackoffDB - MaxDLSpreadDB);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
