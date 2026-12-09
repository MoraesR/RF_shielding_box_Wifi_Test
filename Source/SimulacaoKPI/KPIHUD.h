#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "KPIHUD.generated.h"

class AKPIBenchActor;

struct FKPIModuleHitBox
{
	FBox2D Bounds;
	int32 ModuleIndex = INDEX_NONE;
};

UCLASS()
class SIMULACAOKPI_API AKPIHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	/** Handles left-click when cursor is unlocked ([M]) to toggle modules directly on the HUD. */
	bool HandleMouseClick(const FVector2D& MousePos);

private:
	AKPIBenchActor* FindBench();

	// Glassmorphic UI primitives
	void DrawGlassPanel(float X, float Y, float W, float H, const FLinearColor& BorderCol = FLinearColor(0.30f, 0.72f, 0.92f, 0.58f), const FLinearColor& FillCol = FLinearColor(0.04f, 0.08f, 0.13f, 0.80f), bool bTopAccent = true);
	void DrawDivider(float X, float Y, float W);
	void DrawKeycap(float X, float Y, float W, float H, const FString& KeyText, const FString& DescText);
	void DrawToggleSwitch(float X, float Y, float W, float H, bool bOn, bool bHighlighted);
	void DrawSignalBars(float X, float Y, float RSSIDBm);
	void DrawWiFiIcon(float CenterX, float CenterY, float Scale, const FLinearColor& Color);

	// Main HUD sections matching the AR concept layout
	void DrawTopHeaderPills(AKPIBenchActor* Bench);
	void DrawTelemetryPanel(AKPIBenchActor* Bench);
	void DrawControlsPanel(AKPIBenchActor* Bench);
	void DrawModulesPanel(AKPIBenchActor* Bench);
	void DrawLiveGraph(AKPIBenchActor* Bench);
	void DrawWorldARCallouts(AKPIBenchActor* Bench);

	UPROPERTY()
	TWeakObjectPtr<AKPIBenchActor> CachedBench;

	TArray<FKPIModuleHitBox> ModuleHitBoxes;
};
