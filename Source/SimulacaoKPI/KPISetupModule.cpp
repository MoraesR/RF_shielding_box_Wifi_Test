#include "KPISetupModule.h"
#include "KPIBenchActor.h"
#include "SimulacaoKPI.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "DrawDebugHelpers.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

// ============================================================================
// UKPISetupModule (Abstract Base)
// ============================================================================

UKPISetupModule::UKPISetupModule()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UKPISetupModule::SetCoupled(bool bNewCoupled)
{
	if (!bNewCoupled && !bAllowDecouple)
	{
		return;
	}
	bCoupled = bNewCoupled;
	SetVisibility(bCoupled, true);
}

void UKPISetupModule::UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample)
{
	SetVisibility(bCoupled, true);
}

FString UKPISetupModule::GetStatusSummary() const
{
	return bCoupled ? TEXT("ACOPLADO") : TEXT("DESACOPLADO");
}

void UKPISetupModule::AssignStaticMesh(UStaticMeshComponent* Comp, const TCHAR* AssetPath)
{
	if (!Comp)
	{
		return;
	}
	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, AssetPath))
	{
		Comp->SetStaticMesh(Mesh);
	}
}

UStaticMeshComponent* UKPISetupModule::CreateChildMesh(AActor* OwnerActor, const FName& Name, USceneComponent* Parent, const FVector& RelLoc, const FRotator& RelRot, const FVector& Scale, bool bRuntimeSpawn)
{
	if (!OwnerActor || !Parent)
	{
		return nullptr;
	}

	UStaticMeshComponent* Comp = nullptr;
	if (bRuntimeSpawn)
	{
		Comp = NewObject<UStaticMeshComponent>(OwnerActor, Name);
		if (Comp)
		{
			Comp->SetupAttachment(Parent);
			Comp->RegisterComponent();
		}
	}
	else
	{
		Comp = OwnerActor->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		if (Comp)
		{
			Comp->SetupAttachment(Parent);
		}
	}

	if (Comp)
	{
		Comp->SetRelativeLocation(RelLoc);
		Comp->SetRelativeRotation(RelRot);
		Comp->SetRelativeScale3D(Scale);
	}
	return Comp;
}

UTextRenderComponent* UKPISetupModule::CreateChildLabel(AActor* OwnerActor, const FName& Name, USceneComponent* Parent, const FVector& RelLoc, const FString& Text, const FColor& Color, float WorldSize, bool bRuntimeSpawn)
{
	if (!OwnerActor || !Parent)
	{
		return nullptr;
	}

	UTextRenderComponent* Label = nullptr;
	if (bRuntimeSpawn)
	{
		Label = NewObject<UTextRenderComponent>(OwnerActor, Name);
		if (Label)
		{
			Label->SetupAttachment(Parent);
			Label->RegisterComponent();
		}
	}
	else
	{
		Label = OwnerActor->CreateDefaultSubobject<UTextRenderComponent>(Name);
		if (Label)
		{
			Label->SetupAttachment(Parent);
		}
	}

	if (Label)
	{
		Label->SetRelativeLocation(RelLoc);
		Label->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetVerticalAlignment(EVRTA_TextCenter);
		Label->SetText(FText::FromString(Text));
		Label->SetTextRenderColor(Color);
		Label->SetWorldSize(WorldSize);
	}
	return Label;
}

// ============================================================================
// 1. UKPIAccessPointModule
// ============================================================================

UKPIAccessPointModule::UKPIAccessPointModule()
{
	ModuleSlot = EKPISetupModuleSlot::AccessPoint;
	ModuleDisplayName = TEXT("AP Wi-Fi 6E/7");
	bCoupled = true;
	bInsideShieldBox = true;
}

void UKPIAccessPointModule::InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn)
{
	SetupAttachment(InParentComp);
	SetRelativeLocation(InsideLocalPos);

	APMeshComp = CreateChildMesh(OwnerActor, TEXT("SM_AP_WiFi7"), this, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector, bRuntimeSpawn);
	APLabelComp = CreateChildLabel(OwnerActor, TEXT("LabelAP"), this, FVector(0.0f, 0.0f, 22.0f), TEXT("AP WI-FI 6E/7"), FColor(255, 190, 120), 4.2f, bRuntimeSpawn);
}

void UKPIAccessPointModule::LoadModuleMeshes()
{
	AssignStaticMesh(APMeshComp, TEXT("/Game/Meshes/SM_AP_WiFi7.SM_AP_WiFi7"));
}

void UKPIAccessPointModule::BuildModuleMaterials(UMaterialInterface* BaseMat)
{
	if (!BaseMat || !APMeshComp)
	{
		return;
	}
	APHeatMID = UMaterialInstanceDynamic::Create(BaseMat, this);
	if (APHeatMID)
	{
		APHeatMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.88f, 0.28f, 0.10f));
		APMeshComp->SetMaterial(0, APHeatMID);
	}
}

void UKPIAccessPointModule::ApplyToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.bAPInsideBox = bInsideShieldBox;
}

void UKPIAccessPointModule::ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const
{
	// Decoupled AP: outside box (no +26W greenhouse source) and max attenuation to emulate disconnected link
	InOutConfig.bAPInsideBox = false;
	InOutConfig.AttenuationDB = 95.0f;
	InOutConfig.bAutoRvRSweep = false;
}

void UKPIAccessPointModule::SyncFromPreset(EKPIPreset Preset)
{
	bCoupled = true;
	bInsideShieldBox = (Preset == EKPIPreset::Baseline);
}

void UKPIAccessPointModule::UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample)
{
	Super::UpdateModuleVisuals(DeltaTime, VisualTime, Config, Sample);
	if (!bCoupled)
	{
		return;
	}

	const FVector TargetPos = bInsideShieldBox ? InsideLocalPos : OutsideLocalPos;
	SetRelativeLocation(FMath::VInterpTo(GetRelativeLocation(), TargetPos, DeltaTime, 5.0f));

	if (APHeatMID)
	{
		const FLinearColor APCol = bInsideShieldBox ? FLinearColor(0.88f, 0.24f, 0.08f) : FLinearColor(0.18f, 0.48f, 0.78f);
		APHeatMID->SetVectorParameterValue(TEXT("Color"), APCol);
	}

	if (APLabelComp)
	{
		APLabelComp->SetText(FText::FromString(bInsideShieldBox ? TEXT("AP (DENTRO - 26W)") : TEXT("AP (FORA - SMA)")));
	}
}

void UKPIAccessPointModule::DrawModuleOverlays(UWorld* World, const AKPIBenchActor* Bench, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) const
{
	if (!World || !Bench || !bCoupled)
	{
		return;
	}

	const FVector APPos = GetAPWorldPosition();
	const FVector DUTPos = Bench->GetDUTWorldPosition();
	const FVector SMAPos = Bench->GetSMAWorldPosition();

	// Coax path when AP is outside the shield box
	if (!bInsideShieldBox)
	{
		const FColor CoaxColor(240, 190, 50);
		if (const UKPIRFAttenuatorModule* AttenMod = Cast<UKPIRFAttenuatorModule>(Bench->FindModuleBySlot(EKPISetupModuleSlot::RFAttenuator)))
		{
			if (AttenMod->IsCoupled())
			{
				const FVector AttenPos = AttenMod->GetAttenuatorWorldPosition();
				DrawDebugLine(World, APPos, AttenPos, CoaxColor, false, -1.0f, 0, 2.2f);
				DrawDebugLine(World, AttenPos, SMAPos, CoaxColor, false, -1.0f, 0, 2.2f);
			}
			else
			{
				DrawDebugLine(World, APPos, SMAPos, CoaxColor, false, -1.0f, 0, 2.2f);
			}
		}
		else
		{
			DrawDebugLine(World, APPos, SMAPos, CoaxColor, false, -1.0f, 0, 2.2f);
		}
	}

	// RF Signal Waves (AP/SMA -> DUT) only if DUT is also coupled
	const UKPISetupModule* DUTMod = Bench->FindModuleBySlot(EKPISetupModuleSlot::DUT);
	if (DUTMod && !DUTMod->IsCoupled())
	{
		return;
	}

	const FVector RFOrigin = bInsideShieldBox ? APPos : (SMAPos + FVector(6.0f, 0.0f, 0.0f));
	FColor RFColor = FColor(50, 235, 110);
	if (Sample.bInCooldown)
	{
		RFColor = FColor(90, 140, 200);
	}
	else if (Sample.bNearFieldSaturated)
	{
		RFColor = FColor(255, 50, 50);
	}
	else if (Sample.RSSIDBm < -65.0f)
	{
		RFColor = FColor(255, 195, 45);
	}

	if (!Sample.bInCooldown)
	{
		for (int32 i = 0; i < 3; ++i)
		{
			const float Phase = FMath::Frac(VisualTime * 1.4f + i * 0.333f);
			const FVector WavePos = FMath::Lerp(RFOrigin, DUTPos, Phase);
			const float Radius = 2.0f + Phase * 5.0f;
			DrawDebugCircle(World, WavePos, Radius, 16, RFColor, false, -1.0f, 0, 1.4f, FVector(0.0f, 1.0f, 0.0f), FVector(0.0f, 0.0f, 1.0f), false);
		}
		DrawDebugLine(World, RFOrigin, DUTPos, RFColor, false, -1.0f, 0, 1.2f);
	}
}

FString UKPIAccessPointModule::GetStatusSummary() const
{
	if (!bCoupled) return TEXT("OFF");
	return bInsideShieldBox ? TEXT("DENTRO (26W)") : TEXT("FORA (SMA)");
}

FVector UKPIAccessPointModule::GetAPWorldPosition() const
{
	return GetComponentLocation() + FVector(0.0f, 0.0f, 6.0f);
}

// ============================================================================
// 2. UKPIRFAttenuatorModule
// ============================================================================

UKPIRFAttenuatorModule::UKPIRFAttenuatorModule()
{
	ModuleSlot = EKPISetupModuleSlot::RFAttenuator;
	ModuleDisplayName = TEXT("Atenuador RF");
	bCoupled = false;
}

void UKPIRFAttenuatorModule::InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn)
{
	SetupAttachment(InParentComp);
	SetRelativeLocation(FVector(-52.0f, -20.0f, 83.0f));

	AttenuatorMeshComp = CreateChildMesh(OwnerActor, TEXT("SM_RFAttenuator"), this, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector, bRuntimeSpawn);
	AttenuatorLabelComp = CreateChildLabel(OwnerActor, TEXT("LabelAttenuator"), this, FVector(0.0f, 0.0f, 12.5f), TEXT("ATENUADOR RF"), FColor(160, 230, 180), 3.8f, bRuntimeSpawn);
}

void UKPIRFAttenuatorModule::LoadModuleMeshes()
{
	AssignStaticMesh(AttenuatorMeshComp, TEXT("/Game/Meshes/SM_RFAttenuator.SM_RFAttenuator"));
}

void UKPIRFAttenuatorModule::BuildModuleMaterials(UMaterialInterface* BaseMat)
{
	if (!BaseMat || !AttenuatorMeshComp)
	{
		return;
	}
	AttenuatorLedMID = UMaterialInstanceDynamic::Create(BaseMat, this);
	if (AttenuatorLedMID)
	{
		AttenuatorLedMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.15f, 0.15f, 0.15f));
		AttenuatorMeshComp->SetMaterial(1, AttenuatorLedMID);
	}
}

void UKPIRFAttenuatorModule::ApplyToConfig(FKPIConfig& InOutConfig) const
{
	if (!InOutConfig.bAPInsideBox)
	{
		InOutConfig.AttenuationDB = AttenuationDB;
		InOutConfig.bAutoRvRSweep = bAutoRvRSweep;
	}
	else
	{
		InOutConfig.AttenuationDB = 0.0f;
		InOutConfig.bAutoRvRSweep = false;
	}
}

void UKPIRFAttenuatorModule::ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.AttenuationDB = 0.0f;
	InOutConfig.bAutoRvRSweep = false;
}

void UKPIRFAttenuatorModule::SyncFromPreset(EKPIPreset Preset)
{
	switch (Preset)
	{
	case EKPIPreset::Baseline:
		bCoupled = false;
		AttenuationDB = 0.0f;
		bAutoRvRSweep = false;
		break;
	case EKPIPreset::Phase1_Immediate:
	case EKPIPreset::Phase2_Hardware:
		bCoupled = true;
		AttenuationDB = 4.0f;
		bAutoRvRSweep = false;
		break;
	case EKPIPreset::Phase3_WINTER:
		bCoupled = true;
		AttenuationDB = 0.0f;
		bAutoRvRSweep = true;
		break;
	default:
		break;
	}
}

void UKPIRFAttenuatorModule::UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample)
{
	Super::UpdateModuleVisuals(DeltaTime, VisualTime, Config, Sample);
	if (!bCoupled)
	{
		return;
	}

	// Keep AttenuationDB synced with automatic RvR sweep progression
	if (bAutoRvRSweep && !Config.bAPInsideBox)
	{
		AttenuationDB = Config.AttenuationDB;
	}

	if (AttenuatorLedMID)
	{
		const FLinearColor LedCol = Config.bAPInsideBox ? FLinearColor(0.12f, 0.12f, 0.14f) : FLinearColor(0.10f, 0.95f, 0.45f);
		AttenuatorLedMID->SetVectorParameterValue(TEXT("Color"), LedCol);
	}

	if (AttenuatorLabelComp)
	{
		AttenuatorLabelComp->SetText(FText::FromString(
			Config.bAPInsideBox ? TEXT("ATENUADOR (INATIVO)") : FString::Printf(TEXT("ATENUADOR: %.0f dB"), Sample.AttenuationDB)));
	}
}

FString UKPIRFAttenuatorModule::GetStatusSummary() const
{
	if (!bCoupled) return TEXT("OFF");
	return bAutoRvRSweep ? FString::Printf(TEXT("RvR %.0fdB"), AttenuationDB) : FString::Printf(TEXT("%.0f dB"), AttenuationDB);
}

FVector UKPIRFAttenuatorModule::GetAttenuatorWorldPosition() const
{
	return GetComponentLocation() + FVector(0.0f, 0.0f, 3.2f);
}

// ============================================================================
// 3. UKPIHoneycombFansModule
// ============================================================================

UKPIHoneycombFansModule::UKPIHoneycombFansModule()
{
	ModuleSlot = EKPISetupModuleSlot::HoneycombFans;
	ModuleDisplayName = TEXT("Fans Honeycomb");
	bCoupled = false;
	bFansPowered = false;
}

void UKPIHoneycombFansModule::InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn)
{
	SetupAttachment(InParentComp);
	SetRelativeLocation(FVector::ZeroVector);

	HoneycombLeftComp   = CreateChildMesh(OwnerActor, TEXT("SM_HoneycombLeft"),   this, FVector(-37.0f, 0.0f, 112.0f), FRotator(0.0f, 180.0f, 0.0f), FVector::OneVector, bRuntimeSpawn);
	HoneycombRightComp  = CreateChildMesh(OwnerActor, TEXT("SM_HoneycombRight"),  this, FVector( 37.0f, 0.0f, 112.0f), FRotator::ZeroRotator,        FVector::OneVector, bRuntimeSpawn);
	FanIntakeRotorComp  = CreateChildMesh(OwnerActor, TEXT("SM_FanIntakeRotor"),  this, FVector(-40.5f, 0.0f, 112.0f), FRotator::ZeroRotator,        FVector::OneVector, bRuntimeSpawn);
	FanExhaustRotorComp = CreateChildMesh(OwnerActor, TEXT("SM_FanExhaustRotor"), this, FVector( 40.5f, 0.0f, 112.0f), FRotator::ZeroRotator,        FVector::OneVector, bRuntimeSpawn);
}

void UKPIHoneycombFansModule::LoadModuleMeshes()
{
	AssignStaticMesh(HoneycombLeftComp,   TEXT("/Game/Meshes/SM_HoneycombFanUnit.SM_HoneycombFanUnit"));
	AssignStaticMesh(HoneycombRightComp,  TEXT("/Game/Meshes/SM_HoneycombFanUnit.SM_HoneycombFanUnit"));
	AssignStaticMesh(FanIntakeRotorComp,  TEXT("/Game/Meshes/SM_FanRotor.SM_FanRotor"));
	AssignStaticMesh(FanExhaustRotorComp, TEXT("/Game/Meshes/SM_FanRotor.SM_FanRotor"));
}

void UKPIHoneycombFansModule::ApplyToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.bHoneycombFansEnabled = bFansPowered;
}

void UKPIHoneycombFansModule::ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.bHoneycombFansEnabled = false;
}

void UKPIHoneycombFansModule::SyncFromPreset(EKPIPreset Preset)
{
	const bool bEnable = (Preset == EKPIPreset::Phase2_Hardware || Preset == EKPIPreset::Phase3_WINTER);
	bCoupled = bEnable;
	bFansPowered = bEnable;
}

void UKPIHoneycombFansModule::UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample)
{
	Super::UpdateModuleVisuals(DeltaTime, VisualTime, Config, Sample);
	if (!bCoupled || !bFansPowered)
	{
		return;
	}

	const float FanSpin = DeltaTime * 780.0f;
	if (FanIntakeRotorComp)  FanIntakeRotorComp->AddLocalRotation(FRotator(FanSpin, 0.0f, 0.0f));
	if (FanExhaustRotorComp) FanExhaustRotorComp->AddLocalRotation(FRotator(-FanSpin, 0.0f, 0.0f));
}

void UKPIHoneycombFansModule::DrawModuleOverlays(UWorld* World, const AKPIBenchActor* Bench, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) const
{
	if (!World || !Bench || !bCoupled || !bFansPowered)
	{
		return;
	}

	for (int32 i = 0; i < 3; ++i)
	{
		const float Flow = FMath::Frac(VisualTime * 1.8f + i * 0.33f);
		const float XPos = FMath::Lerp(-48.0f, 48.0f, Flow);
		const FVector P0 = Bench->GetActorTransform().TransformPosition(FVector(XPos, -8.0f + i * 8.0f, 112.0f));
		const FVector P1 = Bench->GetActorTransform().TransformPosition(FVector(XPos + 11.0f, -8.0f + i * 8.0f, 112.0f));
		const FColor AirCol = (Flow < 0.5f) ? FColor(60, 210, 255) : FColor(255, 145, 50);
		DrawDebugDirectionalArrow(World, P0, P1, 3.5f, AirCol, false, -1.0f, 0, 1.8f);
	}
}

FString UKPIHoneycombFansModule::GetStatusSummary() const
{
	if (!bCoupled) return TEXT("OFF");
	return bFansPowered ? TEXT("ON (FLUXO)") : TEXT("STANDBY");
}

// ============================================================================
// 4. UKPIVBUSHubModule
// ============================================================================

UKPIVBUSHubModule::UKPIVBUSHubModule()
{
	ModuleSlot = EKPISetupModuleSlot::VBUSHub;
	ModuleDisplayName = TEXT("Hub VBUS");
	bCoupled = false;
	bCutVBUSCharging = true;
}

void UKPIVBUSHubModule::ApplyToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.bUSBChargingActive = !bCutVBUSCharging;
}

void UKPIVBUSHubModule::ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const
{
	// Without a controllable VBUS hub, USB directly charges the DUT (+PMIC heat)
	InOutConfig.bUSBChargingActive = true;
}

void UKPIVBUSHubModule::SyncFromPreset(EKPIPreset Preset)
{
	const bool bUseHub = (Preset != EKPIPreset::Baseline);
	bCoupled = bUseHub;
	bCutVBUSCharging = bUseHub;
}

FString UKPIVBUSHubModule::GetStatusSummary() const
{
	if (!bCoupled) return TEXT("OFF (CARGA ON)");
	return bCutVBUSCharging ? TEXT("CORTE VBUS") : TEXT("PASS-THROUGH");
}

// ============================================================================
// 5. UKPIDUTFixtureModule
// ============================================================================

UKPIDUTFixtureModule::UKPIDUTFixtureModule()
{
	ModuleSlot = EKPISetupModuleSlot::DUTFixture;
	ModuleDisplayName = TEXT("Fixture RF");
	bCoupled = false;
}

void UKPIDUTFixtureModule::InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn)
{
	SetupAttachment(InParentComp);
	SetRelativeLocation(FVector(14.0f, 0.0f, 87.5f));

	FixtureMeshComp = CreateChildMesh(OwnerActor, TEXT("SM_DUT_Fixture"), this, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector, bRuntimeSpawn);
}

void UKPIDUTFixtureModule::LoadModuleMeshes()
{
	AssignStaticMesh(FixtureMeshComp, TEXT("/Game/Meshes/SM_DUT_Fixture.SM_DUT_Fixture"));
}

void UKPIDUTFixtureModule::ApplyToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.bFixedFixture = true;
}

void UKPIDUTFixtureModule::ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.bFixedFixture = false;
}

void UKPIDUTFixtureModule::SyncFromPreset(EKPIPreset Preset)
{
	bCoupled = (Preset != EKPIPreset::Baseline);
}

void UKPIDUTFixtureModule::UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample)
{
	Super::UpdateModuleVisuals(DeltaTime, VisualTime, Config, Sample);
}

FString UKPIDUTFixtureModule::GetStatusSummary() const
{
	return bCoupled ? TEXT("FIXO (LOW GRR)") : TEXT("OFF (MANUAL)");
}

// ============================================================================
// 6. UKPIUSBCableModule
// ============================================================================

UKPIUSBCableModule::UKPIUSBCableModule()
{
	ModuleSlot = EKPISetupModuleSlot::USBCable;
	ModuleDisplayName = TEXT("Cabo USB");
	bCoupled = true;
	bShieldedUSB2 = false;
}

void UKPIUSBCableModule::ApplyToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.bUSB3Interference = !bShieldedUSB2;
}

void UKPIUSBCableModule::ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.bUSB3Interference = false;
}

void UKPIUSBCableModule::SyncFromPreset(EKPIPreset Preset)
{
	bCoupled = true;
	bShieldedUSB2 = (Preset != EKPIPreset::Baseline);
}

void UKPIUSBCableModule::DrawModuleOverlays(UWorld* World, const AKPIBenchActor* Bench, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) const
{
	if (!World || !Bench || !bCoupled)
	{
		return;
	}

	const FVector LaptopPos = Bench->GetLaptopWorldPosition();
	const FVector DUTPos = Bench->GetDUTWorldPosition();
	const FColor UsbColor = Config.bUSBChargingActive ? FColor(255, 80, 60) : FColor(90, 220, 200);
	DrawDebugLine(World, LaptopPos + FVector(0.0f, -6.0f, 0.0f), DUTPos + FVector(4.0f, -6.0f, -1.0f), UsbColor, false, -1.0f, 0, 1.6f);
}

FString UKPIUSBCableModule::GetStatusSummary() const
{
	if (!bCoupled) return TEXT("OFF");
	return bShieldedUSB2 ? TEXT("USB 2.0 BLIND.") : TEXT("USB 3.0 (EMI)");
}

// ============================================================================
// 7. UKPILANInterfaceModule
// ============================================================================

UKPILANInterfaceModule::UKPILANInterfaceModule()
{
	ModuleSlot = EKPISetupModuleSlot::LANInterface;
	ModuleDisplayName = TEXT("Interface LAN");
	bCoupled = true;
	bUse25GbE = false;
}

void UKPILANInterfaceModule::ApplyToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.bUse25GbEBackhaul = bUse25GbE;
}

void UKPILANInterfaceModule::ApplyDecoupledFallbackToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.bUse25GbEBackhaul = false;
}

void UKPILANInterfaceModule::SyncFromPreset(EKPIPreset Preset)
{
	bCoupled = true;
	bUse25GbE = (Preset == EKPIPreset::Phase2_Hardware || Preset == EKPIPreset::Phase3_WINTER);
}

void UKPILANInterfaceModule::DrawModuleOverlays(UWorld* World, const AKPIBenchActor* Bench, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample) const
{
	if (!World || !Bench || !bCoupled)
	{
		return;
	}

	const UKPIAccessPointModule* APMod = Cast<UKPIAccessPointModule>(Bench->FindModuleBySlot(EKPISetupModuleSlot::AccessPoint));
	if (!APMod || !APMod->IsCoupled())
	{
		return;
	}

	const FVector LaptopPos = Bench->GetLaptopWorldPosition();
	const FVector APPos = APMod->GetAPWorldPosition();
	const FColor LanColor = bUse25GbE ? FColor(40, 190, 255) : FColor(235, 200, 45);
	DrawDebugLine(World, LaptopPos, APPos + FVector(0.0f, 8.0f, -2.0f), LanColor, false, -1.0f, 0, 1.8f);
}

FString UKPILANInterfaceModule::GetStatusSummary() const
{
	if (!bCoupled) return TEXT("OFF");
	return bUse25GbE ? TEXT("2.5GbE") : TEXT("1GbE");
}

// ============================================================================
// 8. UKPIDUTModule
// ============================================================================

UKPIDUTModule::UKPIDUTModule()
{
	ModuleSlot = EKPISetupModuleSlot::DUT;
	ModuleDisplayName = TEXT("Android DUT");
	bCoupled = true;
}

void UKPIDUTModule::InitializeSubComponents(AActor* OwnerActor, USceneComponent* InParentComp, bool bRuntimeSpawn)
{
	SetupAttachment(InParentComp);
	SetRelativeLocation(FVector(14.0f, 0.0f, 87.5f));

	DUTMeshComp = CreateChildMesh(OwnerActor, TEXT("SM_DUT_Android"), this, FVector(0.0f, 0.0f, 5.4f), FRotator::ZeroRotator, FVector::OneVector, bRuntimeSpawn);
	DUTLabelComp = CreateChildLabel(OwnerActor, TEXT("LabelDUT"), this, FVector(0.0f, 0.0f, 16.5f), TEXT("DUT ANDROID"), FColor(120, 255, 220), 4.2f, bRuntimeSpawn);
}

void UKPIDUTModule::LoadProfilesFromJSON()
{
	AvailableProfiles.Reset();
	const FString JsonPath = FPaths::ProjectConfigDir() / TEXT("DUT_Profiles_6Tiers.json");
	FString JsonStr;
	if (!FFileHelper::LoadFileToString(JsonStr, *JsonPath))
	{
		AvailableProfiles.Add(FKPIDUTProfile());
		ActiveProfileIndex = 0;
		return;
	}

	TSharedPtr<FJsonObject> RootObj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		AvailableProfiles.Add(FKPIDUTProfile());
		ActiveProfileIndex = 0;
		return;
	}

	const TArray<TSharedPtr<FJsonValue>>* ProfilesArr = nullptr;
	if (RootObj->TryGetArrayField(TEXT("profiles"), ProfilesArr) && ProfilesArr)
	{
		for (const TSharedPtr<FJsonValue>& Val : *ProfilesArr)
		{
			const TSharedPtr<FJsonObject> Obj = Val.IsValid() ? Val->AsObject() : nullptr;
			if (!Obj.IsValid())
			{
				continue;
			}

			FKPIDUTProfile P;
			Obj->TryGetStringField(TEXT("profile_id"), P.ProfileId);
			Obj->TryGetStringField(TEXT("tier"), P.Tier);
			Obj->TryGetStringField(TEXT("soc_family"), P.SoCFamily);
			Obj->TryGetStringField(TEXT("hw_phase"), P.HWPhase);
			Obj->TryGetNumberField(TEXT("ram_gb"), P.RamGB);
			Obj->TryGetNumberField(TEXT("storage_gb"), P.StorageGB);
			Obj->TryGetNumberField(TEXT("bat_cycles"), P.BatCycles);
			Obj->TryGetBoolField(TEXT("root_available"), P.bRootAvailable);

			const TSharedPtr<FJsonObject>* WifiObj = nullptr;
			if (Obj->TryGetObjectField(TEXT("wifi_profile"), WifiObj) && WifiObj && WifiObj->IsValid())
			{
				(*WifiObj)->TryGetBoolField(TEXT("supports_6ghz"), P.bSupports6GHz);
				(*WifiObj)->TryGetNumberField(TEXT("max_bw_mhz"), P.MaxBandwidthMHz);
				(*WifiObj)->TryGetNumberField(TEXT("max_nss"), P.MaxNSS);
				(*WifiObj)->TryGetNumberField(TEXT("max_goodput_5ghz_mbps"), P.MaxGoodput5GHzMbps);
				if (!(*WifiObj)->TryGetNumberField(TEXT("max_goodput_6ghz_mbps"), P.MaxGoodput6GHzMbps))
				{
					P.MaxGoodput6GHzMbps = P.bSupports6GHz ? (P.MaxGoodput5GHzMbps * 1.25f) : 0.0f;
				}
			}

			const TSharedPtr<FJsonObject>* ThermObj = nullptr;
			if (Obj->TryGetObjectField(TEXT("thermal_profile"), ThermObj) && ThermObj && ThermObj->IsValid())
			{
				(*ThermObj)->TryGetNumberField(TEXT("soc_load_w"), P.SoCLoadW);
				(*ThermObj)->TryGetNumberField(TEXT("charging_cell_w"), P.ChargingCellW);
				(*ThermObj)->TryGetNumberField(TEXT("board_pmic_w"), P.BoardPMICW);
				(*ThermObj)->TryGetNumberField(TEXT("soc_cap_jk"), P.SoCCapJK);
				(*ThermObj)->TryGetNumberField(TEXT("bat_cap_jk"), P.BatCapJK);
				(*ThermObj)->TryGetNumberField(TEXT("dvt_thermal_penalty"), P.DVTThermalPenalty);
			}

			AvailableProfiles.Add(P);
		}
	}

	if (AvailableProfiles.Num() == 0)
	{
		AvailableProfiles.Add(FKPIDUTProfile());
		ActiveProfileIndex = 0;
	}
	else
	{
		ActiveProfileIndex = FMath::Clamp(ActiveProfileIndex, 0, AvailableProfiles.Num() - 1);
	}
}

void UKPIDUTModule::CycleProfile(int32 Direction)
{
	if (AvailableProfiles.Num() == 0)
	{
		return;
	}
	ActiveProfileIndex = (ActiveProfileIndex + Direction + AvailableProfiles.Num()) % AvailableProfiles.Num();
}

const FKPIDUTProfile& UKPIDUTModule::GetActiveProfile() const
{
	return AvailableProfiles.IsValidIndex(ActiveProfileIndex) ? AvailableProfiles[ActiveProfileIndex] : FallbackProfile;
}

void UKPIDUTModule::LoadModuleMeshes()
{
	AssignStaticMesh(DUTMeshComp, TEXT("/Game/Meshes/SM_DUT_Android.SM_DUT_Android"));
}

void UKPIDUTModule::BuildModuleMaterials(UMaterialInterface* BaseMat)
{
	if (!BaseMat || !DUTMeshComp)
	{
		return;
	}
	DUTThermalMID = UMaterialInstanceDynamic::Create(BaseMat, this);
	if (DUTThermalMID)
	{
		DUTThermalMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.10f, 0.65f, 0.92f));
		DUTMeshComp->SetMaterial(0, DUTThermalMID);
	}
}

void UKPIDUTModule::ApplyToConfig(FKPIConfig& InOutConfig) const
{
	InOutConfig.ActiveDUT = GetActiveProfile();
}

void UKPIDUTModule::UpdateModuleVisuals(float DeltaTime, float VisualTime, const FKPIConfig& Config, const FKPITelemetrySample& Sample)
{
	Super::UpdateModuleVisuals(DeltaTime, VisualTime, Config, Sample);
	if (!bCoupled)
	{
		return;
	}

	// Thermal heat-map color on Android DUT (28 C cool blue -> 36 C green -> 41 C yellow -> 46+ C red)
	if (DUTThermalMID)
	{
		const float Alpha = FMath::Clamp((Sample.BatteryTempC - 28.0f) / 18.0f, 0.0f, 1.0f);
		FLinearColor HeatColor;
		if (Alpha < 0.45f)
		{
			HeatColor = FMath::Lerp(FLinearColor(0.08f, 0.72f, 0.95f), FLinearColor(0.20f, 0.85f, 0.30f), Alpha / 0.45f);
		}
		else if (Alpha < 0.75f)
		{
			HeatColor = FMath::Lerp(FLinearColor(0.20f, 0.85f, 0.30f), FLinearColor(0.98f, 0.65f, 0.08f), (Alpha - 0.45f) / 0.30f);
		}
		else
		{
			const float Pulse = 0.75f + 0.25f * FMath::Sin(VisualTime * 8.0f);
			HeatColor = FLinearColor(1.0f * Pulse, 0.08f, 0.05f);
		}
		DUTThermalMID->SetVectorParameterValue(TEXT("Color"), HeatColor);
	}

	if (DUTLabelComp)
	{
		DUTLabelComp->SetText(FText::FromString(FString::Printf(TEXT("DUT: %.1f C | %.0f Mbps"), Sample.BatteryTempC, Sample.ThroughputMbps)));
	}
}

FString UKPIDUTModule::GetStatusSummary() const
{
	if (!bCoupled) return TEXT("OFF");
	return GetActiveProfile().Tier;
}

FVector UKPIDUTModule::GetDUTWorldPosition() const
{
	return GetComponentLocation() + FVector(0.0f, 0.0f, 6.5f);
}
