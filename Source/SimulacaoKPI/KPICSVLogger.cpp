#include "KPICSVLogger.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"

void FKPICSVLogger::AppendSample(const FKPIConfig& Config, const FKPITelemetrySample& Sample)
{
	const FString Row = FString::Printf(
		TEXT("%d,%.1f,%s,%s,%s,%s,%s,%d,%d,%d,%d,%d,%.1f,%.1f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%d,%d,%.2f,%.2f,%s,%s,%d,%d,%d"),
		Sample.RunIndex,
		Sample.SimTimeSec,
		*Config.ActiveDUT.ProfileId,
		*Config.ActiveDUT.Tier,
		*Config.ActiveDUT.HWPhase,
		*KPIHelpers::PresetToString(Config.ActivePreset).Replace(TEXT(","), TEXT(";")),
		*KPIHelpers::BandToString(Config.Band),
		Config.bAPInsideBox ? 1 : 0,
		Config.bUSBChargingActive ? 1 : 0,
		Config.bHoneycombFansEnabled ? 1 : 0,
		Config.bThermalGateEnabled ? 1 : 0,
		Config.bFixedFixture ? 1 : 0,
		Sample.AttenuationDB,
		Sample.ThermalTxBackoffDB,
		Sample.BoxTempC,
		Sample.ShellTempC,
		Sample.BatteryTempC,
		Sample.SoCTempC,
		Sample.RSSIDBm,
		Sample.RSSIUplinkDBm,
		Sample.MCSIndex,
		Sample.MCSIndexUL,
		Sample.NSS,
		Sample.ThroughputMbps,
		Sample.ThroughputULMbps,
		*KPIHelpers::ThermalStatusToString(Sample.ThermalStatus),
		*KPIHelpers::SampleQualityToString(Sample.SampleQuality),
		Sample.bInCooldown ? 1 : 0,
		Sample.bThermalConfounded ? 1 : 0,
		Sample.bNearFieldSaturated ? 1 : 0
	);

	Rows.Add(Row);
}

void FKPICSVLogger::ResetBuffer()
{
	Rows.Reset();
}

FString FKPICSVLogger::FlushToDisk()
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("WINTER_Telemetry");
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	PlatformFile.CreateDirectoryTree(*Dir);

	const FString Timestamp = FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"));
	const FString FilePath = Dir / FString::Printf(TEXT("kpi_winter_%s.csv"), *Timestamp);

	// rssi is the DOWNLINK level (what ADB reports on the DUT) and is independent of
	// tx_backoff_db; rssi_ul is the level at the AP and is the one the backoff moves.
	// run_index identifies the replicate: group by it to get the Gage R&R variance components.
	// sample_quality is the authoritative Data Quality Gate label (VALID / THERMAL_CONFOUNDED /
	// GATED). Drop the GATED rows by mask before training: their zeros were never measured.
	FString Content = TEXT("run_index,timestamp_s,dut_profile,hw_tier,hw_phase,preset,band,ap_inside,usb_charging,honeycomb_fans,thermal_gate,fixed_fixture,attenuation_db,tx_backoff_db,box_temp_c,shell_temp_c,temp_battery,temp_soc,rssi,rssi_ul,mcs,mcs_ul,nss,throughput_mbps,throughput_ul_mbps,thermal_status,sample_quality,in_cooldown,thermal_confounded,near_field_saturated\n");
	for (const FString& Row : Rows)
	{
		Content += Row;
		Content += TEXT("\n");
	}

	if (FFileHelper::SaveStringToFile(Content, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		LastSavedPath = FPaths::ConvertRelativePathToFull(FilePath);
		return LastSavedPath;
	}

	return FString();
}
