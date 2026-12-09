#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KPISimTypes.h"
#include "KPIThermoRFModel.h"
#include "KPICSVLogger.h"
#include "KPISetupModule.h"
#include "KPIBenchActor.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInstanceDynamic;

UCLASS()
class SIMULACAOKPI_API AKPIBenchActor : public AActor
{
	GENERATED_BODY()

public:
	AKPIBenchActor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Initial preset applied on BeginPlay (allows A/B maps to configure Bench A = Baseline, Bench B = Phase2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Setup")
	EKPIPreset InitialPreset = EKPIPreset::Baseline;

	/** Human-readable bench identifier shown on the 3D banner and A/B HUD comparator. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Setup")
	FString BenchLabel = TEXT("BANCADA KPI");

	// --- Modular Plug-and-Play Setup API (E4.9) ---
	UFUNCTION(BlueprintCallable, Category = "KPI|Modules")
	void RefreshRegisteredModules();

	UFUNCTION(BlueprintCallable, Category = "KPI|Modules")
	void RebuildConfigFromModules();

	UFUNCTION(BlueprintCallable, Category = "KPI|Modules")
	UKPISetupModule* FindModuleBySlot(EKPISetupModuleSlot Slot) const;

	UFUNCTION(BlueprintCallable, Category = "KPI|Modules")
	void CoupleModule(UKPISetupModule* Module);

	UFUNCTION(BlueprintCallable, Category = "KPI|Modules")
	void DecoupleModule(UKPISetupModule* Module);

	UFUNCTION(BlueprintCallable, Category = "KPI|Modules")
	void ToggleModuleBySlot(EKPISetupModuleSlot Slot);

	/** Dynamically instantiates, attaches, and couples a new UKPISetupModule subclass at runtime. */
	UFUNCTION(BlueprintCallable, Category = "KPI|Modules")
	UKPISetupModule* AttachNewModule(TSubclassOf<UKPISetupModule> ModuleClass);

	/** Decouples and optionally destroys a module occupying the given slot. */
	UFUNCTION(BlueprintCallable, Category = "KPI|Modules")
	bool DetachModuleBySlot(EKPISetupModuleSlot Slot, bool bDestroyComponent = false);

	const TArray<TObjectPtr<UKPISetupModule>>& GetRegisteredModules() const { return RegisteredModules; }

	// Interactive modular rack selector (HUD + PlayerController)
	void CycleSelectedModule(int32 Direction);
	void ToggleSelectedModuleCoupling();
	int32 GetSelectedModuleIndex() const { return SelectedModuleIndex; }

	// Interactive controls called by PlayerController
	void ApplyPreset(EKPIPreset Preset);
	void ToggleAPPosition();
	void ToggleUSBCharging();
	void ToggleUSB3Interference();
	void ToggleHoneycombFans();
	void ToggleFixture();
	void ToggleThermalGate();
	void CycleWiFiBand();
	void ToggleBackhaul();
	void AdjustAttenuation(float DeltaDB);
	void ToggleAutoRvRSweep();
	void ToggleXRayLid();
	void CycleTimeScale();
	void CycleDUTProfile(int32 Direction);
	void ResetSimulation();
	FString ExportCSVNow();

	// World-space anchor helpers used by modular debug overlays
	FVector GetDUTWorldPosition() const;
	FVector GetLaptopWorldPosition() const;
	FVector GetSMAWorldPosition() const;

	const FKPIConfig& GetConfig() const { return Config; }
	const FKPITelemetrySample& GetCurrentSample() const { return SimModel.GetCurrentSample(); }
	const TArray<FKPITelemetrySample>& GetHistory() const { return SimModel.GetHistory(); }
	int32 GetConfoundedSeconds() const { return SimModel.GetConfoundedSeconds(); }
	int32 GetValidSeconds() const { return SimModel.GetValidSeconds(); }
	int32 GetGatedSeconds() const { return SimModel.GetGatedSeconds(); }
	int32 GetCSVRows() const { return CSVLogger.GetBufferedRows(); }
	const FString& GetLastCSVPath() const { return CSVLogger.GetLastSavedPath(); }
	const FString& GetToastMessage() const { return ToastMessage; }
	float GetToastTimer() const { return ToastTimer; }

	// Default modular setup components (exposed in Editor Details for direct coupling/decoupling)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KPI|Modules")
	TObjectPtr<UKPIAccessPointModule> AccessPointModule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KPI|Modules")
	TObjectPtr<UKPIRFAttenuatorModule> AttenuatorModule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KPI|Modules")
	TObjectPtr<UKPIHoneycombFansModule> HoneycombFansModule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KPI|Modules")
	TObjectPtr<UKPIVBUSHubModule> VBUSHubModule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KPI|Modules")
	TObjectPtr<UKPIDUTFixtureModule> DUTFixtureModule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KPI|Modules")
	TObjectPtr<UKPIUSBCableModule> USBCableModule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KPI|Modules")
	TObjectPtr<UKPILANInterfaceModule> LANInterfaceModule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KPI|Modules")
	TObjectPtr<UKPIDUTModule> DUTModule;

private:
	UStaticMeshComponent* CreateMeshPart(const FName& Name, USceneComponent* Parent, const FVector& RelLoc, const FRotator& RelRot = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector);
	UTextRenderComponent* CreateLabel(const FName& Name, USceneComponent* Parent, const FVector& RelLoc, const FString& Text, const FColor& Color, float WorldSize = 5.5f);
	void LoadCustom3DMeshes();
	void BuildDynamicMaterials();

	void UpdateVisuals(float DeltaTime);
	void DrawDynamicPhysicsOverlays();
	void ShowToast(const FString& Msg, float Duration = 4.0f);

	// Core fixed bench structure (Workbench, Shield Box Base & Lid, QA Laptop)
	UPROPERTY()
	TObjectPtr<USceneComponent> BenchRoot;

	UPROPERTY()
	TObjectPtr<USceneComponent> LidHinge;

	UPROPERTY()
	TObjectPtr<USceneComponent> LaptopRoot;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> WorkbenchComp;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ShieldBoxBaseComp;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ShieldBoxLidComp;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> QALaptopComp;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCubeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> BenchTitleLabel;

	/** Active registry of all UKPISetupModule components attached to this bench (default + dynamic). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UKPISetupModule>> RegisteredModules;

	int32 SelectedModuleIndex = 0;

	FKPIConfig Config;
	FKPIThermoRFModel SimModel;
	FKPICSVLogger CSVLogger;

	/** Scratch buffer for the 1 Hz samples SimModel emits in a single frame (kept to avoid per-tick allocation). */
	TArray<FKPITelemetrySample> PendingSamples;

	float VisualTime = 0.0f;
	FString ToastMessage;
	float ToastTimer = 0.0f;
};
