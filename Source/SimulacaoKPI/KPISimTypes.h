#pragma once

#include "CoreMinimal.h"
#include "KPISimTypes.generated.h"

UENUM(BlueprintType)
enum class EKPIPreset : uint8
{
	Baseline        UMETA(DisplayName = "Baseline (Setup Atual)"),
	Phase1_Immediate UMETA(DisplayName = "Fase 1 (AP Fora + VBUS Off + Gate)"),
	Phase2_Hardware UMETA(DisplayName = "Fase 2 (+ Honeycomb + Atenuador + 2.5GbE)"),
	Phase3_WINTER   UMETA(DisplayName = "Fase 3 / WINTER (+ RvR Auto + CSV 1Hz)"),
	Custom          UMETA(DisplayName = "Customizado")
};

UENUM(BlueprintType)
enum class EWiFiBand : uint8
{
	Band_2_4GHz UMETA(DisplayName = "2.4 GHz (40 MHz)"),
	Band_5GHz   UMETA(DisplayName = "5 GHz (160 MHz)"),
	Band_6GHz   UMETA(DisplayName = "6 GHz (160 MHz / Wi-Fi 6E-7)")
};

/**
 * Data Quality Gate verdict for a single 1 Hz sample. This is the label a downstream
 * consumer (WINTER / LightGBM) must branch on, and it is deliberately separate from
 * EThermalHALStatus: the latter is what the Android device reports about itself, this is
 * what the bench says about the measurement. Precedence is Gated > ThermalConfounded > Valid.
 */
UENUM(BlueprintType)
enum class EKPISampleQuality : uint8
{
	/** Traffic running and the ThermalHAL below MODERATE: usable as an RvR point. */
	Valid             UMETA(DisplayName = "VALID"),

	/** Traffic running but throttled: the throughput is real yet caused by thermal mitigation,
	 *  not by the RF level. Unusable as an RvR point, but it is the positive class for WINTER. */
	ThermalConfounded UMETA(DisplayName = "THERMAL_CONFOUNDED"),

	/** The bench itself paused traffic to cool down. Throughput is zero by construction and was
	 *  never measured, so these rows must be MASKED OUT of training, not fed in as zeros. */
	Gated             UMETA(DisplayName = "GATED")
};

UENUM(BlueprintType)
enum class EThermalHALStatus : uint8
{
	NONE     UMETA(DisplayName = "NONE"),
	LIGHT    UMETA(DisplayName = "LIGHT"),
	MODERATE UMETA(DisplayName = "MODERATE"),
	SEVERE   UMETA(DisplayName = "SEVERE"),
	CRITICAL UMETA(DisplayName = "CRITICAL")
};

USTRUCT(BlueprintType)
struct FKPIDUTProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	FString ProfileId = TEXT("MID_02_QTI_PVT1");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	FString Tier = TEXT("Medio");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	FString SoCFamily = TEXT("Qualcomm SM7635");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	FString HWPhase = TEXT("PVT1");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	int32 RamGB = 12;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	int32 StorageGB = 256;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	int32 BatCycles = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	bool bRootAvailable = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	bool bSupports6GHz = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	float MaxBandwidthMHz = 160.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	int32 MaxNSS = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	float MaxGoodput5GHzMbps = 1680.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	float MaxGoodput6GHzMbps = 2150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	float SoCLoadW = 3.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	float ChargingCellW = 0.30f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	float BoardPMICW = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	float SoCCapJK = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	float BatCapJK = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	float DVTThermalPenalty = 1.0f;
};

USTRUCT(BlueprintType)
struct FKPIConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Preset")
	EKPIPreset ActivePreset = EKPIPreset::Baseline;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|RF")
	EWiFiBand Band = EWiFiBand::Band_5GHz;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Hardware")
	bool bAPInsideBox = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Hardware")
	bool bUSBChargingActive = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Hardware")
	bool bUSB3Interference = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Hardware")
	bool bHoneycombFansEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Hardware")
	bool bThermalGateEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Hardware")
	bool bUse25GbEBackhaul = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Hardware")
	bool bFixedFixture = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Visual")
	bool bXRayLid = false; // false = fechada com tampa transparente; true = tampa removida (aberta)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|RF", meta = (ClampMin = "0.0", ClampMax = "95.0"))
	float AttenuationDB = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|RF")
	bool bAutoRvRSweep = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Sim")
	float TimeScale = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Sim")
	float AmbientTempC = 24.0f;

	/**
	 * Base seed of the bench's random stream. The actual stream is seeded from
	 * (BaseSeed, RunIndex), so a given pair always replays bit-for-bit while consecutive
	 * runs differ - which is what a Gage R&R study needs from its replicates.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Metrologia")
	int32 BaseSeed = 1337;

	/** Hardware profile loaded from Config/DUT_Profiles_6Tiers.json (SAM NDA-safe). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|DUT")
	FKPIDUTProfile ActiveDUT;

	void ApplyPreset(EKPIPreset Preset)
	{
		ActivePreset = Preset;
		switch (Preset)
		{
		case EKPIPreset::Baseline:
			bAPInsideBox = true;
			bUSBChargingActive = true;
			bUSB3Interference = true;
			bHoneycombFansEnabled = false;
			bThermalGateEnabled = false;
			bUse25GbEBackhaul = false;
			bFixedFixture = false;
			AttenuationDB = 0.0f;
			bAutoRvRSweep = false;
			break;

		case EKPIPreset::Phase1_Immediate:
			bAPInsideBox = false;
			bUSBChargingActive = false;
			bUSB3Interference = false;
			bHoneycombFansEnabled = false;
			bThermalGateEnabled = true;
			bUse25GbEBackhaul = false;
			bFixedFixture = true;
			AttenuationDB = 4.0f; // Sweet spot (~ -40 dBm)
			bAutoRvRSweep = false;
			break;

		case EKPIPreset::Phase2_Hardware:
			bAPInsideBox = false;
			bUSBChargingActive = false;
			bUSB3Interference = false;
			bHoneycombFansEnabled = true;
			bThermalGateEnabled = true;
			bUse25GbEBackhaul = true;
			bFixedFixture = true;
			AttenuationDB = 4.0f;
			bAutoRvRSweep = false;
			break;

		case EKPIPreset::Phase3_WINTER:
			bAPInsideBox = false;
			bUSBChargingActive = false;
			bUSB3Interference = false;
			bHoneycombFansEnabled = true;
			bThermalGateEnabled = true;
			bUse25GbEBackhaul = true;
			bFixedFixture = true;
			AttenuationDB = 0.0f;
			bAutoRvRSweep = true;
			break;

		default:
			break;
		}
	}
};

USTRUCT(BlueprintType)
struct FKPITelemetrySample
{
	GENERATED_BODY()

	/** Which replicate this sample belongs to. Group the CSV by it to run the Gage R&R ANOVA. */
	UPROPERTY(BlueprintReadOnly)
	int32 RunIndex = 0;

	UPROPERTY(BlueprintReadOnly)
	float SimTimeSec = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	float BoxTempC = 25.0f;

	/** Outer aluminium enclosure temperature (Item 10: two-node shield box, slow soak). */
	UPROPERTY(BlueprintReadOnly)
	float ShellTempC = 24.5f;

	UPROPERTY(BlueprintReadOnly)
	float BatteryTempC = 29.0f;

	UPROPERTY(BlueprintReadOnly)
	float SoCTempC = 36.0f;

	/** Downlink RSSI (AP -> DUT), i.e. the level the DUT reports via ADB. Independent of the DUT's own TX power. */
	UPROPERTY(BlueprintReadOnly)
	float RSSIDBm = -40.0f;

	/** Uplink RSSI (DUT -> AP), measured at the AP. This is where the ThermalHAL TX power backoff shows up. */
	UPROPERTY(BlueprintReadOnly)
	float RSSIUplinkDBm = -46.0f;

	/** TX power backoff currently applied by the ThermalHAL to the DUT radio (dB). */
	UPROPERTY(BlueprintReadOnly)
	float ThermalTxBackoffDB = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	float AttenuationDB = 0.0f;

	/** Downlink goodput (the headline KPI RvR figure). */
	UPROPERTY(BlueprintReadOnly)
	float ThroughputMbps = 0.0f;

	/** Uplink goodput. Carries the thermal TX backoff, unlike the downlink. */
	UPROPERTY(BlueprintReadOnly)
	float ThroughputULMbps = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	int32 MCSIndex = 11;

	UPROPERTY(BlueprintReadOnly)
	int32 MCSIndexUL = 11;

	UPROPERTY(BlueprintReadOnly)
	int32 NSS = 2;

	/** What the Android device reports about itself. */
	UPROPERTY(BlueprintReadOnly)
	EThermalHALStatus ThermalStatus = EThermalHALStatus::NONE;

	/** What the bench says about this measurement. Authoritative label - branch on this. */
	UPROPERTY(BlueprintReadOnly)
	EKPISampleQuality SampleQuality = EKPISampleQuality::Valid;

	UPROPERTY(BlueprintReadOnly)
	bool bInCooldown = false;

	/** Kept for continuity with the existing THERMAL_CONFOUNDED gate; always derived from SampleQuality. */
	UPROPERTY(BlueprintReadOnly)
	bool bThermalConfounded = false;

	UPROPERTY(BlueprintReadOnly)
	bool bNearFieldSaturated = false;

	UPROPERTY(BlueprintReadOnly)
	bool bBackhaulCapped = false;
};

namespace KPIHelpers
{
	inline FString PresetToString(EKPIPreset Preset)
	{
		switch (Preset)
		{
		case EKPIPreset::Baseline:         return TEXT("BASELINE (Atual)");
		case EKPIPreset::Phase1_Immediate: return TEXT("FASE 1 (AP Fora + VBUS Off + Gate)");
		case EKPIPreset::Phase2_Hardware:  return TEXT("FASE 2 (+ Honeycomb + Atenuador + 2.5GbE)");
		case EKPIPreset::Phase3_WINTER:    return TEXT("FASE 3 / WINTER (+ RvR Auto + CSV 1Hz)");
		default:                            return TEXT("CUSTOMIZADO");
		}
	}

	inline FString BandToString(EWiFiBand Band)
	{
		switch (Band)
		{
		case EWiFiBand::Band_2_4GHz: return TEXT("2.4 GHz");
		case EWiFiBand::Band_5GHz:   return TEXT("5 GHz");
		case EWiFiBand::Band_6GHz:   return TEXT("6 GHz");
		default:                     return TEXT("5 GHz");
		}
	}

	/** Occupied channel bandwidth of each band, in MHz (matches the EWiFiBand display names). */
	inline float BandBandwidthMHz(EWiFiBand Band)
	{
		switch (Band)
		{
		case EWiFiBand::Band_2_4GHz: return 40.0f;
		case EWiFiBand::Band_5GHz:   return 160.0f;
		case EWiFiBand::Band_6GHz:   return 160.0f;
		default:                     return 160.0f;
		}
	}

	inline FString SampleQualityToString(EKPISampleQuality Quality)
	{
		switch (Quality)
		{
		case EKPISampleQuality::Valid:             return TEXT("VALID");
		case EKPISampleQuality::ThermalConfounded: return TEXT("THERMAL_CONFOUNDED");
		case EKPISampleQuality::Gated:             return TEXT("GATED");
		default:                                    return TEXT("VALID");
		}
	}

	inline FString ThermalStatusToString(EThermalHALStatus Status)
	{
		switch (Status)
		{
		case EThermalHALStatus::NONE:     return TEXT("NONE");
		case EThermalHALStatus::LIGHT:    return TEXT("LIGHT");
		case EThermalHALStatus::MODERATE: return TEXT("MODERATE");
		case EThermalHALStatus::SEVERE:   return TEXT("SEVERE");
		case EThermalHALStatus::CRITICAL: return TEXT("CRITICAL");
		default:                          return TEXT("NONE");
		}
	}
}
