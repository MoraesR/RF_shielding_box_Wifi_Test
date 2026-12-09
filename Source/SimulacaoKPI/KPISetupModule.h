#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "KPISimTypes.h"
#include "KPISetupModule.generated.h"

class AKPIBenchActor;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * Functional hardware slot on the KPI Wi-Fi test bench.
 * Each slot can hold a plug-and-play UKPISetupModule subclass that can be
 * coupled or decoupled freely in the Editor or at runtime.
 */
UENUM(BlueprintType)
enum class EKPISetupModuleSlot : uint8
{
	AccessPoint   UMETA(DisplayName = "Access Point Wi-Fi"),
	RFAttenuator  UMETA(DisplayName = "Atenuador RF Programavel"),
	HoneycombFans UMETA(DisplayName = "Ventoinhas RF Honeycomb"),
	VBUSHub       UMETA(DisplayName = "Hub USB / Corte VBUS"),
	DUTFixture    UMETA(DisplayName = "Fixture Acrilico RF"),
	USBCable      UMETA(DisplayName = "Cabo USB (2.0 / 3.0)"),
	LANInterface  UMETA(DisplayName = "Interface LAN (1GbE / 2.5GbE)"),
	DUT           UMETA(DisplayName = "Android DUT (Perfil SAM)")
};

/**
 * Abstract base class for plug-and-play hardware modules on AKPIBenchActor (E4.9).
 *
 * Modules own their 3D visual sub-components, dynamic materials, and hardware parameters.
 * When coupled (bCoupled == true), ApplyToConfig() projects the module's parameters into
 * FKPIConfig so FKPIThermoRFModel simulates the resulting topology without any core changes.
 * When decoupled (bCoupled == false), ApplyDecoupledFallbackToConfig() restores safe
 * uncoupled physics defaults and hides the module's 3D meshes.
 */
UCLASS(Abstract, Blueprintable, ClassGroup = (KPI), meta = (BlueprintSpawnableComponent))
class SIMULACAOKPI_API UKPISetupModule : public USceneComponent
{
	GENERATED_BODY()

public:
	UKPISetupModule();

	/** Functional slot filled by this module. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KPI|Module")
	EKPISetupModuleSlot ModuleSlot = EKPISetupModuleSlot::AccessPoint;

	/** Human-readable name displayed on HUD and toast messages. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Module")
	FString ModuleDisplayName = TEXT("Modulo Generico");

	/** Whether this module is currently coupled (physically attached & active) in the bench topology. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Module")
	bool bCoupled = true;

	/** Whether this module may be decoupled at runtime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KPI|Module")
	bool bAllowDecouple = true;

	UFUNCTION(BlueprintCallable, Category = "KPI|Module")
	virtual void SetCoupled(bool bNewCoupled);

	UFUNCTION(BlueprintCallable, Category = "KPI|Module")
	void ToggleCoupled() { SetCoupled(!bCoupled); }

	UFUNCTION(BlueprintPure, Category = "KPI|Module")
	bool IsCoupled() const { return bCoupled; }

	virtual void InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn = false) {}

	/** Loads static meshes for this module from /Game/Meshes/. */
	virtual void LoadModuleMeshes() {}

	/** Creates dynamic materials owned by this module. */
	virtual void BuildModuleMaterials(UMaterialInterface* BaseMat) {}

	/** Projects this module's coupled hardware parameters into FKPIConfig. */
	virtual void ApplyToConfig(FKPIConfig& InOutConfig) const {}

	/** Projects safe defaults into FKPIConfig when this module is decoupled. */
	virtual void ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const {}

	/** Syncs internal module state when a high-level preset is applied to the bench. */
	virtual void SyncFromPreset(EKPIPreset Preset) {}

	/** Updates 3D transforms, animations, labels, materials, and visibility each tick. */
	virtual void UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample);

	/** Draws dynamic debug overlays (cables, RF waves, airflow) associated with this module. */
	virtual void DrawModuleOverlays(UWorld* World, const AKPIBenchActor* Bench, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) const {}

	/** Short status string shown in the HUD modular rack. */
	UFUNCTION(BlueprintPure, Category = "KPI|Module")
	virtual FString GetStatusSummary() const;

protected:
	static void AssignStaticMesh(UStaticMeshComponent* Comp, const TCHAR* AssetPath);
	static UStaticMeshComponent* CreateChildMesh(AActor* OwnerActor, const FName& Name, USceneComponent* Parent, const FVector& RelLoc = FVector::ZeroVector, const FRotator& RelRot = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector, bool bRuntimeSpawn = false);
	static UTextRenderComponent* CreateChildLabel(AActor* OwnerActor, const FName& Name, USceneComponent* Parent, const FVector& RelLoc, const FString& Text, const FColor& Color, float WorldSize = 4.2f, bool bRuntimeSpawn = false);
};

// ============================================================================
// 1. Access Point Wi-Fi 6E/7 Module
// ============================================================================
UCLASS(ClassGroup = (KPI), meta = (BlueprintSpawnableComponent))
class SIMULACAOKPI_API UKPIAccessPointModule : public UKPISetupModule
{
	GENERATED_BODY()

public:
	UKPIAccessPointModule();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|AP")
	bool bInsideShieldBox = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|AP")
	FVector InsideLocalPos = FVector(-14.0f, -10.0f, 88.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|AP")
	FVector OutsideLocalPos = FVector(-68.0f, 0.0f, 83.0f);

	virtual void InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn = false) override;

	virtual void LoadModuleMeshes() override;
	virtual void BuildModuleMaterials(UMaterialInterface* BaseMat) override;
	virtual void ApplyToConfig(FKPIConfig& InOutConfig) const override;
	virtual void ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const override;
	virtual void SyncFromPreset(EKPIPreset Preset) override;
	virtual void UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) override;
	virtual void DrawModuleOverlays(UWorld* World, const AKPIBenchActor* Bench, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) const override;
	virtual FString GetStatusSummary() const override;

	FVector GetAPWorldPosition() const;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> APMeshComp;

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> APLabelComp;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> APHeatMID;
};

// ============================================================================
// 2. Programmable USB RF Attenuator Module
// ============================================================================
UCLASS(ClassGroup = (KPI), meta = (BlueprintSpawnableComponent))
class SIMULACAOKPI_API UKPIRFAttenuatorModule : public UKPISetupModule
{
	GENERATED_BODY()

public:
	UKPIRFAttenuatorModule();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Attenuator", meta = (ClampMin = "0.0", ClampMax = "95.0"))
	float AttenuationDB = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Attenuator")
	bool bAutoRvRSweep = false;

	virtual void InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn = false) override;

	virtual void LoadModuleMeshes() override;
	virtual void BuildModuleMaterials(UMaterialInterface* BaseMat) override;
	virtual void ApplyToConfig(FKPIConfig& InOutConfig) const override;
	virtual void ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const override;
	virtual void SyncFromPreset(EKPIPreset Preset) override;
	virtual void UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) override;
	virtual FString GetStatusSummary() const override;

	FVector GetAttenuatorWorldPosition() const;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> AttenuatorMeshComp;

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> AttenuatorLabelComp;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AttenuatorLedMID;
};

// ============================================================================
// 3. External RF Honeycomb Ventilation & 7-Blade Axial Fans Module
// ============================================================================
UCLASS(ClassGroup = (KPI), meta = (BlueprintSpawnableComponent))
class SIMULACAOKPI_API UKPIHoneycombFansModule : public UKPISetupModule
{
	GENERATED_BODY()

public:
	UKPIHoneycombFansModule();

	/** When coupled, controls whether the external intake/exhaust fans are powered on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|Honeycomb")
	bool bFansPowered = false;

	virtual void InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn = false) override;

	virtual void LoadModuleMeshes() override;
	virtual void ApplyToConfig(FKPIConfig& InOutConfig) const override;
	virtual void ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const override;
	virtual void SyncFromPreset(EKPIPreset Preset) override;
	virtual void UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) override;
	virtual void DrawModuleOverlays(UWorld* World, const AKPIBenchActor* Bench, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) const override;
	virtual FString GetStatusSummary() const override;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> HoneycombLeftComp;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> HoneycombRightComp;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FanIntakeRotorComp;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FanExhaustRotorComp;
};

// ============================================================================
// 4. Controllable VBUS Hub Module (uhubctl / sysfs charging cut)
// ============================================================================
UCLASS(ClassGroup = (KPI), meta = (BlueprintSpawnableComponent))
class SIMULACAOKPI_API UKPIVBUSHubModule : public UKPISetupModule
{
	GENERATED_BODY()

public:
	UKPIVBUSHubModule();

	/** When coupled and true, physically cuts VBUS charging power to eliminate PMIC heat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|VBUS")
	bool bCutVBUSCharging = true;

	virtual void ApplyToConfig(FKPIConfig& InOutConfig) const override;
	virtual void ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const override;
	virtual void SyncFromPreset(EKPIPreset Preset) override;
	virtual FString GetStatusSummary() const override;
};

// ============================================================================
// 5. RF-Transparent Acrylic DUT Fixture Module
// ============================================================================
UCLASS(ClassGroup = (KPI), meta = (BlueprintSpawnableComponent))
class SIMULACAOKPI_API UKPIDUTFixtureModule : public UKPISetupModule
{
	GENERATED_BODY()

public:
	UKPIDUTFixtureModule();

	virtual void InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn = false) override;

	virtual void LoadModuleMeshes() override;
	virtual void ApplyToConfig(FKPIConfig& InOutConfig) const override;
	virtual void ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const override;
	virtual void SyncFromPreset(EKPIPreset Preset) override;
	virtual void UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) override;
	virtual FString GetStatusSummary() const override;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FixtureMeshComp;
};

// ============================================================================
// 6. USB Cable Module (USB 2.0 Shielded w/ Ferrite vs USB 3.0 EMI)
// ============================================================================
UCLASS(ClassGroup = (KPI), meta = (BlueprintSpawnableComponent))
class SIMULACAOKPI_API UKPIUSBCableModule : public UKPISetupModule
{
	GENERATED_BODY()

public:
	UKPIUSBCableModule();

	/** true = shielded USB 2.0 w/ ferrite (no 2.4 GHz EMI); false = unshielded USB 3.0 (+EMI). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|USB")
	bool bShieldedUSB2 = false;

	virtual void ApplyToConfig(FKPIConfig& InOutConfig) const override;
	virtual void ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const override;
	virtual void SyncFromPreset(EKPIPreset Preset) override;
	virtual void DrawModuleOverlays(UWorld* World, const AKPIBenchActor* Bench, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) const override;
	virtual FString GetStatusSummary() const override;
};

// ============================================================================
// 7. LAN Backhaul Interface Module (1GbE vs 2.5GbE)
// ============================================================================
UCLASS(ClassGroup = (KPI), meta = (BlueprintSpawnableComponent))
class SIMULACAOKPI_API UKPILANInterfaceModule : public UKPISetupModule
{
	GENERATED_BODY()

public:
	UKPILANInterfaceModule();

	/** true = 2.5GbE backhaul (~2350 Mbps cap); false = 1GbE backhaul (~940 Mbps cap). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KPI|LAN")
	bool bUse25GbE = false;

	virtual void ApplyToConfig(FKPIConfig& InOutConfig) const override;
	virtual void ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const override;
	virtual void SyncFromPreset(EKPIPreset Preset) override;
	virtual void DrawModuleOverlays(UWorld* World, const AKPIBenchActor* Bench, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) const override;
	virtual FString GetStatusSummary() const override;
};

// ============================================================================
// 8. Android DUT Module (SAM 6-Tier Profiles + Thermal Heatmap)
// ============================================================================
UCLASS(ClassGroup = (KPI), meta = (BlueprintSpawnableComponent))
class SIMULACAOKPI_API UKPIDUTModule : public UKPISetupModule
{
	GENERATED_BODY()

public:
	UKPIDUTModule();

	virtual void InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn = false) override;
	void LoadProfilesFromJSON();
	void CycleProfile(int32 Direction);
	const FKPIDUTProfile& GetActiveProfile() const;
	int32 GetActiveProfileIndex() const { return ActiveProfileIndex; }
	int32 GetProfileCount() const { return AvailableProfiles.Num(); }

	virtual void LoadModuleMeshes() override;
	virtual void BuildModuleMaterials(UMaterialInterface* BaseMat) override;
	virtual void ApplyToConfig(FKPIConfig& InOutConfig) const override;
	virtual void UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) override;
	virtual FString GetStatusSummary() const override;

	FVector GetDUTWorldPosition() const;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> DUTMeshComp;

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> DUTLabelComp;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DUTThermalMID;

private:
	TArray<FKPIDUTProfile> AvailableProfiles;
	int32 ActiveProfileIndex = 3; // Default: MID_02_QTI_PVT1
	FKPIDUTProfile FallbackProfile;
};
