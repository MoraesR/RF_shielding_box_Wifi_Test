#pragma once

#include "CoreMinimal.h"
#include "KPISimTypes.h"

/**
 * Exports 1 Hz Thermo-RF telemetry CSV compatible with WINTER (Processo 04 - LightGBM + SHAP).
 */
class FKPICSVLogger
{
public:
	void AppendSample(const FKPIConfig& Config, const FKPITelemetrySample& Sample);
	void ResetBuffer();
	FString FlushToDisk();

	int32 GetBufferedRows() const { return Rows.Num(); }
	const FString& GetLastSavedPath() const { return LastSavedPath; }

private:
	TArray<FString> Rows;
	FString LastSavedPath;
};
