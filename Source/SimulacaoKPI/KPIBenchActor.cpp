#include "KPIBenchActor.h"
#include "SimulacaoKPI.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "DrawDebugHelpers.h"

AKPIBenchActor::AKPIBenchActor()
{
	PrimaryActorTick.bCanEverTick = true;

	BenchRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BenchRoot"));
	SetRootComponent(BenchRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		FallbackCubeMesh = CubeFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (MatFinder.Succeeded())
	{
		BaseMaterial = MatFinder.Object;
	}

	// 1. Fixed Industrial ESD Workbench + RF Shield Box Base & Glass Lid + QA Laptop
	WorkbenchComp = CreateMeshPart(TEXT("SM_LabWorkbench"), BenchRoot, FVector::ZeroVector);

	ShieldBoxBaseComp = CreateMeshPart(TEXT("SM_ShieldBoxBase"), BenchRoot, FVector(0.0f, 0.0f, 83.0f));
	BenchTitleLabel = CreateLabel(TEXT("LabelShieldBox"), BenchRoot, FVector(0.0f, 26.0f, 146.0f), TEXT("BANCADA KPI"), FColor(200, 225, 255), 6.2f);

	LidHinge = CreateDefaultSubobject<USceneComponent>(TEXT("LidHinge"));
	LidHinge->SetupAttachment(BenchRoot);
	LidHinge->SetRelativeLocation(FVector(0.0f, 0.0f, 127.0f));
	ShieldBoxLidComp = CreateMeshPart(TEXT("SM_ShieldBoxLid"), LidHinge, FVector::ZeroVector);

	LaptopRoot = CreateDefaultSubobject<USceneComponent>(TEXT("LaptopRoot"));
	LaptopRoot->SetupAttachment(BenchRoot);
	LaptopRoot->SetRelativeLocation(FVector(74.0f, 0.0f, 83.0f));
	LaptopRoot->SetRelativeRotation(FRotator(0.0f, -20.0f, 0.0f));

	QALaptopComp = CreateMeshPart(TEXT("SM_QALaptop"), LaptopRoot, FVector::ZeroVector);
	CreateLabel(TEXT("LabelLaptop"), LaptopRoot, FVector(0.0f, 0.0f, 27.0f), TEXT("NOTEBOOK QA (iperf3 + ADB)"), FColor(180, 210, 255), 4.0f);

	// 2. Plug-and-Play Hardware Modules (E4.9) — freely couplable/decouplable in Editor or Runtime
	AccessPointModule = CreateDefaultSubobject<UKPIAccessPointModule>(TEXT("Mod_AccessPoint"));
	AccessPointModule->InitializeSubComponents(this, BenchRoot, false);

	AttenuatorModule = CreateDefaultSubobject<UKPIRFAttenuatorModule>(TEXT("Mod_RFAttenuator"));
	AttenuatorModule->InitializeSubComponents(this, BenchRoot, false);

	HoneycombFansModule = CreateDefaultSubobject<UKPIHoneycombFansModule>(TEXT("Mod_HoneycombFans"));
	HoneycombFansModule->InitializeSubComponents(this, BenchRoot, false);

	VBUSHubModule = CreateDefaultSubobject<UKPIVBUSHubModule>(TEXT("Mod_VBUSHub"));
	VBUSHubModule->SetupAttachment(BenchRoot);

	DUTFixtureModule = CreateDefaultSubobject<UKPIDUTFixtureModule>(TEXT("Mod_DUTFixture"));
	DUTFixtureModule->InitializeSubComponents(this, BenchRoot, false);

	USBCableModule = CreateDefaultSubobject<UKPIUSBCableModule>(TEXT("Mod_USBCable"));
	USBCableModule->SetupAttachment(BenchRoot);

	LANInterfaceModule = CreateDefaultSubobject<UKPILANInterfaceModule>(TEXT("Mod_LANInterface"));
	LANInterfaceModule->SetupAttachment(BenchRoot);

	DUTModule = CreateDefaultSubobject<UKPIDUTModule>(TEXT("Mod_DUT"));
	DUTModule->InitializeSubComponents(this, BenchRoot, false);
}

UStaticMeshComponent* AKPIBenchActor::CreateMeshPart(const FName& Name, USceneComponent* Parent, const FVector& RelLoc, const FRotator& RelRot, const FVector& Scale)
{
	UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Comp->SetupAttachment(Parent);
	Comp->SetRelativeLocation(RelLoc);
	Comp->SetRelativeRotation(RelRot);
	Comp->SetRelativeScale3D(Scale);
	return Comp;
}

UTextRenderComponent* AKPIBenchActor::CreateLabel(const FName& Name, USceneComponent* Parent, const FVector& RelLoc, const FString& Text, const FColor& Color, float WorldSize)
{
	UTextRenderComponent* Label = CreateDefaultSubobject<UTextRenderComponent>(Name);
	Label->SetupAttachment(Parent);
	Label->SetRelativeLocation(RelLoc);
	Label->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetText(FText::FromString(Text));
	Label->SetTextRenderColor(Color);
	Label->SetWorldSize(WorldSize);
	return Label;
}

void AKPIBenchActor::RefreshRegisteredModules()
{
	RegisteredModules.Reset();

	TInlineComponentArray<UKPISetupModule*> FoundModules;
	GetComponents<UKPISetupModule>(FoundModules);

	for (UKPISetupModule* Mod : FoundModules)
	{
		if (IsValid(Mod))
		{
			RegisteredModules.Add(Mod);
		}
	}

	// Deterministic slot ordering guarantees AccessPoint precedes RFAttenuator, etc.
	RegisteredModules.Sort([](const UKPISetupModule& A, const UKPISetupModule& B)
	{
		return static_cast<uint8>(A.ModuleSlot) < static_cast<uint8>(B.ModuleSlot);
	});

	if (RegisteredModules.Num() > 0)
	{
		SelectedModuleIndex = FMath::Clamp(SelectedModuleIndex, 0, RegisteredModules.Num() - 1);
	}
	else
	{
		SelectedModuleIndex = 0;
	}
}

void AKPIBenchActor::RebuildConfigFromModules()
{
	if (RegisteredModules.Num() == 0)
	{
		RefreshRegisteredModules();
	}

	bool bHasActiveAP = false;
	bool bHasActiveDUT = false;

	for (UKPISetupModule* Mod : RegisteredModules)
	{
		if (!IsValid(Mod))
		{
			continue;
		}

		if (Mod->IsCoupled())
		{
			Mod->ApplyToConfig(Config);
			if (Mod->ModuleSlot == EKPISetupModuleSlot::AccessPoint) bHasActiveAP = true;
			if (Mod->ModuleSlot == EKPISetupModuleSlot::DUT) bHasActiveDUT = true;
		}
		else
		{
			Mod->ApplyDecoupledFallbackToConfig(Config);
		}
	}

	// If either end of the RF link is decoupled, emulate an open/disconnected link
	if (!bHasActiveAP || !bHasActiveDUT)
	{
		Config.AttenuationDB = 95.0f;
		Config.bAutoRvRSweep = false;
	}
}

UKPISetupModule* AKPIBenchActor::FindModuleBySlot(EKPISetupModuleSlot Slot) const
{
	for (const TObjectPtr<UKPISetupModule>& Mod : RegisteredModules)
	{
		if (IsValid(Mod) && Mod->ModuleSlot == Slot)
		{
			return Mod.Get();
		}
	}
	return nullptr;
}

void AKPIBenchActor::CoupleModule(UKPISetupModule* Module)
{
	if (!IsValid(Module))
	{
		return;
	}
	Module->SetCoupled(true);
	Config.ActivePreset = EKPIPreset::Custom;
	RebuildConfigFromModules();
	ShowToast(FString::Printf(TEXT("Modulo ACOPLADO: %s [%s]"), *Module->ModuleDisplayName, *Module->GetStatusSummary()));
}

void AKPIBenchActor::DecoupleModule(UKPISetupModule* Module)
{
	if (!IsValid(Module))
	{
		return;
	}
	Module->SetCoupled(false);
	Config.ActivePreset = EKPIPreset::Custom;
	RebuildConfigFromModules();
	ShowToast(FString::Printf(TEXT("Modulo DESACOPLADO: %s [%s]"), *Module->ModuleDisplayName, *Module->GetStatusSummary()));
}

void AKPIBenchActor::ToggleModuleBySlot(EKPISetupModuleSlot Slot)
{
	if (UKPISetupModule* Mod = FindModuleBySlot(Slot))
	{
		if (Mod->IsCoupled())
		{
			DecoupleModule(Mod);
		}
		else
		{
			CoupleModule(Mod);
		}
	}
}

UKPISetupModule* AKPIBenchActor::AttachNewModule(TSubclassOf<UKPISetupModule> ModuleClass)
{
	if (!*ModuleClass || !BenchRoot)
	{
		return nullptr;
	}

	UKPISetupModule* NewMod = NewObject<UKPISetupModule>(this, ModuleClass);
	if (!NewMod)
	{
		return nullptr;
	}

	// Decouple any existing module occupying the same slot so topologies stay unambiguous
	if (UKPISetupModule* Existing = FindModuleBySlot(NewMod->ModuleSlot))
	{
		Existing->SetCoupled(false);
	}

	NewMod->RegisterComponent();
	NewMod->InitializeSubComponents(this, BenchRoot, true);
	if (!NewMod->GetAttachParent())
	{
		NewMod->SetupAttachment(BenchRoot);
	}
	NewMod->LoadModuleMeshes();
	if (!IsRunningCommandlet())
	{
		NewMod->BuildModuleMaterials(BaseMaterial);
	}
	NewMod->SetCoupled(true);

	RefreshRegisteredModules();
	Config.ActivePreset = EKPIPreset::Custom;
	RebuildConfigFromModules();
	ShowToast(FString::Printf(TEXT("Novo modulo acoplado em runtime: %s"), *NewMod->ModuleDisplayName));
	return NewMod;
}

bool AKPIBenchActor::DetachModuleBySlot(EKPISetupModuleSlot Slot, bool bDestroyComponent)
{
	UKPISetupModule* Mod = FindModuleBySlot(Slot);
	if (!IsValid(Mod))
	{
		return false;
	}

	const FString Name = Mod->ModuleDisplayName;
	Mod->SetCoupled(false);
	if (bDestroyComponent)
	{
		Mod->DestroyComponent();
	}

	RefreshRegisteredModules();
	Config.ActivePreset = EKPIPreset::Custom;
	RebuildConfigFromModules();
	ShowToast(FString::Printf(TEXT("Modulo removido do setup: %s"), *Name));
	return true;
}

void AKPIBenchActor::CycleSelectedModule(int32 Direction)
{
	if (RegisteredModules.Num() == 0)
	{
		RefreshRegisteredModules();
	}
	if (RegisteredModules.Num() == 0)
	{
		return;
	}

	SelectedModuleIndex = (SelectedModuleIndex + Direction + RegisteredModules.Num()) % RegisteredModules.Num();
	if (UKPISetupModule* Mod = RegisteredModules[SelectedModuleIndex])
	{
		ShowToast(FString::Printf(TEXT("Modulo [%d/%d]: %s (%s) — [O] Acoplar/Desacoplar"),
			SelectedModuleIndex + 1, RegisteredModules.Num(), *Mod->ModuleDisplayName, *Mod->GetStatusSummary()), 3.5f);
	}
}

void AKPIBenchActor::ToggleSelectedModuleCoupling()
{
	if (RegisteredModules.IsValidIndex(SelectedModuleIndex))
	{
		if (UKPISetupModule* Mod = RegisteredModules[SelectedModuleIndex])
		{
			if (Mod->IsCoupled())
			{
				DecoupleModule(Mod);
			}
			else
			{
				CoupleModule(Mod);
			}
		}
	}
}

void AKPIBenchActor::LoadCustom3DMeshes()
{
	auto AssignMesh = [](UStaticMeshComponent* Comp, const TCHAR* AssetPath)
	{
		if (!Comp) return;
		if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, AssetPath))
		{
			Comp->SetStaticMesh(Mesh);
		}
	};

	AssignMesh(WorkbenchComp,     TEXT("/Game/Meshes/SM_LabWorkbench.SM_LabWorkbench"));
	AssignMesh(ShieldBoxBaseComp, TEXT("/Game/Meshes/SM_ShieldBoxBase.SM_ShieldBoxBase"));
	AssignMesh(ShieldBoxLidComp,  TEXT("/Game/Meshes/SM_ShieldBoxLid.SM_ShieldBoxLid"));
	AssignMesh(QALaptopComp,      TEXT("/Game/Meshes/SM_QALaptop.SM_QALaptop"));

	for (UKPISetupModule* Mod : RegisteredModules)
	{
		if (IsValid(Mod))
		{
			Mod->LoadModuleMeshes();
		}
	}
}

void AKPIBenchActor::BuildDynamicMaterials()
{
	if (ShieldBoxLidComp)
	{
		if (UMaterialInterface* GlassMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Meshes/M_ShieldBox_GlassLid.M_ShieldBox_GlassLid")))
		{
			ShieldBoxLidComp->SetMaterial(0, GlassMat);
		}
	}

	if (!BaseMaterial)
	{
		return;
	}

	for (UKPISetupModule* Mod : RegisteredModules)
	{
		if (IsValid(Mod))
		{
			Mod->BuildModuleMaterials(BaseMaterial);
		}
	}
}

void AKPIBenchActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		RefreshRegisteredModules();
		LoadCustom3DMeshes();
		if (!IsRunningCommandlet())
		{
			BuildDynamicMaterials();
		}
		RebuildConfigFromModules();
		for (UKPISetupModule* Mod : RegisteredModules)
		{
			if (IsValid(Mod))
			{
				Mod->SetVisibility(Mod->IsCoupled(), true);
			}
		}
	}
}

void AKPIBenchActor::BeginPlay()
{
	Super::BeginPlay();
	RefreshRegisteredModules();
	LoadCustom3DMeshes();

	if (UKPIDUTModule* DUT = Cast<UKPIDUTModule>(FindModuleBySlot(EKPISetupModuleSlot::DUT)))
	{
		DUT->LoadProfilesFromJSON();
	}

	BuildDynamicMaterials();
	ApplyPreset(InitialPreset);
	Config.bXRayLid = false; // Start with transparent lid closed so closed state is clearly visible
	CSVLogger.ResetBuffer();

	if (BenchTitleLabel)
	{
		BenchTitleLabel->SetText(FText::FromString(BenchLabel));
	}
	ShowToast(FString::Printf(TEXT("%s | DUT: %s (%s) | [J/K] DUT | [[/]]+[O] Modulos | [TAB] A/B"),
		*BenchLabel, *Config.ActiveDUT.ProfileId, *Config.ActiveDUT.Tier), 6.0f);
}

void AKPIBenchActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	VisualTime += DeltaTime;

	if (ToastTimer > 0.0f)
	{
		ToastTimer = FMath::Max(0.0f, ToastTimer - DeltaTime);
	}

	// Step() can emit several 1 Hz samples in one frame (high TimeScale or a frame hitch);
	// log all of them so the CSV never skips a second.
	PendingSamples.Reset();
	SimModel.Step(DeltaTime, Config, PendingSamples);
	for (const FKPITelemetrySample& NewSample : PendingSamples)
	{
		CSVLogger.AppendSample(Config, NewSample);
	}

	UpdateVisuals(DeltaTime);
	DrawDynamicPhysicsOverlays();
}

void AKPIBenchActor::UpdateVisuals(float DeltaTime)
{
	const FKPITelemetrySample& Sample = SimModel.GetCurrentSample();

	// Transparent lid visibility: visible (translucent glass) when closed, hidden when open ([X])
	if (ShieldBoxLidComp)
	{
		ShieldBoxLidComp->SetVisibility(!Config.bXRayLid, true);
	}
	if (BenchTitleLabel)
	{
		const FString LidTag = Config.bXRayLid ? TEXT("ABERTA") : TEXT("FECHADA");
		BenchTitleLabel->SetText(FText::FromString(FString::Printf(TEXT("%s [%s]"), *BenchLabel, *LidTag)));
	}

	for (UKPISetupModule* Mod : RegisteredModules)
	{
		if (IsValid(Mod))
		{
			Mod->UpdateModuleVisuals(DeltaTime, VisualTime, Config, Sample);
		}
	}
}

void AKPIBenchActor::DrawDynamicPhysicsOverlays()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FKPITelemetrySample& Sample = SimModel.GetCurrentSample();

	// 1. Each coupled module draws its own cables, RF waves, or airflow
	for (const UKPISetupModule* Mod : RegisteredModules)
	{
		if (IsValid(Mod) && Mod->IsCoupled())
		{
			Mod->DrawModuleOverlays(World, this, VisualTime, Config, Sample);
		}
	}

	// 2. Greenhouse Heat Plumes inside Shield Box when BoxTempC > 30 C (core enclosure physics)
	if (Sample.BoxTempC > 30.0f)
	{
		const float HeatIntensity = FMath::Clamp((Sample.BoxTempC - 30.0f) / 18.0f, 0.1f, 1.0f);
		const FColor HeatCol(255, static_cast<uint8>(170 * (1.0f - HeatIntensity)), 20);
		for (int32 i = 0; i < 4; ++i)
		{
			const float Rise = FMath::Frac(VisualTime * 0.7f + i * 0.25f);
			const FVector Start = GetActorTransform().TransformPosition(FVector(-18.0f + i * 12.0f, -4.0f + (i % 2) * 8.0f, 92.0f + Rise * 20.0f));
			DrawDebugDirectionalArrow(World, Start, Start + FVector(0.0f, 0.0f, 9.0f), 3.0f, HeatCol, false, -1.0f, 0, 1.4f);
		}
	}
}

FVector AKPIBenchActor::GetDUTWorldPosition() const
{
	if (const UKPIDUTModule* DUT = Cast<UKPIDUTModule>(FindModuleBySlot(EKPISetupModuleSlot::DUT)))
	{
		return DUT->GetDUTWorldPosition();
	}
	return GetActorTransform().TransformPosition(FVector(14.0f, 0.0f, 94.0f));
}

FVector AKPIBenchActor::GetLaptopWorldPosition() const
{
	return LaptopRoot ? (LaptopRoot->GetComponentLocation() + FVector(-14.0f, 0.0f, 2.0f)) : GetActorLocation();
}

FVector AKPIBenchActor::GetSMAWorldPosition() const
{
	return GetActorTransform().TransformPosition(FVector(-36.8f, 0.0f, 98.0f));
}

void AKPIBenchActor::ShowToast(const FString& Msg, float Duration)
{
	ToastMessage = Msg;
	ToastTimer = Duration;
	UE_LOG(LogKPISim, Log, TEXT("%s"), *Msg);
}

void AKPIBenchActor::ApplyPreset(EKPIPreset Preset)
{
	Config.ApplyPreset(Preset);
	for (UKPISetupModule* Mod : RegisteredModules)
	{
		if (IsValid(Mod))
		{
			Mod->SyncFromPreset(Preset);
			Mod->SetVisibility(Mod->IsCoupled(), true);
		}
	}
	RebuildConfigFromModules();
	Config.ActivePreset = Preset;
	SimModel.Reset(Config);
	ShowToast(FString::Printf(TEXT("Preset aplicado: %s"), *KPIHelpers::PresetToString(Preset)));
}

void AKPIBenchActor::ToggleAPPosition()
{
	if (UKPIAccessPointModule* AP = Cast<UKPIAccessPointModule>(FindModuleBySlot(EKPISetupModuleSlot::AccessPoint)))
	{
		if (!AP->IsCoupled())
		{
			AP->SetCoupled(true);
		}
		AP->bInsideShieldBox = !AP->bInsideShieldBox;
		Config.ActivePreset = EKPIPreset::Custom;
		RebuildConfigFromModules();
		ShowToast(AP->bInsideShieldBox
			? TEXT("AP movido PARA DENTRO da Shield Box (+26W calor + Near-Field)")
			: TEXT("AP movido PARA FORA da Shield Box (via SMA + Coax)"));
	}
}

void AKPIBenchActor::ToggleUSBCharging()
{
	if (UKPIVBUSHubModule* Hub = Cast<UKPIVBUSHubModule>(FindModuleBySlot(EKPISetupModuleSlot::VBUSHub)))
	{
		const bool bCurrentlyCharging = !Hub->IsCoupled() || !Hub->bCutVBUSCharging;
		if (bCurrentlyCharging)
		{
			Hub->SetCoupled(true);
			Hub->bCutVBUSCharging = true;
		}
		else
		{
			Hub->bCutVBUSCharging = false;
		}
		Config.ActivePreset = EKPIPreset::Custom;
		RebuildConfigFromModules();
		ShowToast(Config.bUSBChargingActive
			? TEXT("Carga USB (VBUS) ATIVA (+calor PMIC)")
			: TEXT("Carga USB (VBUS) CORTADA (Hub VBUS / uhubctl)"));
	}
}

void AKPIBenchActor::ToggleUSB3Interference()
{
	if (UKPIUSBCableModule* Usb = Cast<UKPIUSBCableModule>(FindModuleBySlot(EKPISetupModuleSlot::USBCable)))
	{
		if (!Usb->IsCoupled())
		{
			Usb->SetCoupled(true);
		}
		Usb->bShieldedUSB2 = !Usb->bShieldedUSB2;
		Config.ActivePreset = EKPIPreset::Custom;
		RebuildConfigFromModules();
		ShowToast(Config.bUSB3Interference
			? TEXT("Cabo USB 3.0 acoplado (ruido EMI em 2.4 GHz)")
			: TEXT("Cabo USB 2.0 blindado acoplado (sem ruido EMI 2.4 GHz)"));
	}
}

void AKPIBenchActor::ToggleHoneycombFans()
{
	if (UKPIHoneycombFansModule* Fans = Cast<UKPIHoneycombFansModule>(FindModuleBySlot(EKPISetupModuleSlot::HoneycombFans)))
	{
		const bool bNextState = !(Fans->IsCoupled() && Fans->bFansPowered);
		Fans->SetCoupled(bNextState);
		Fans->bFansPowered = bNextState;
		Config.ActivePreset = EKPIPreset::Custom;
		RebuildConfigFromModules();
		ShowToast(bNextState
			? TEXT("Modulo Honeycomb ACOPLADO + Ventoinhas Externas LIGADAS")
			: TEXT("Modulo Honeycomb DESACOPLADO / Ventoinhas DESLIGADAS"));
	}
}

void AKPIBenchActor::ToggleFixture()
{
	if (UKPIDUTFixtureModule* Fix = Cast<UKPIDUTFixtureModule>(FindModuleBySlot(EKPISetupModuleSlot::DUTFixture)))
	{
		Fix->ToggleCoupled();
		Config.ActivePreset = EKPIPreset::Custom;
		RebuildConfigFromModules();
		ShowToast(Fix->IsCoupled()
			? TEXT("Fixture Acrilico RF ACOPLADO (baixa dispersao Gage R&R)")
			: TEXT("Fixture Acrilico RF DESACOPLADO (posicionamento manual)"));
	}
}

void AKPIBenchActor::ToggleThermalGate()
{
	Config.bThermalGateEnabled = !Config.bThermalGateEnabled;
	Config.ActivePreset = EKPIPreset::Custom;
	// Hysteresis has two branches: it pauses on EITHER T_bat >= 41 C or T_soc >= 72 C, and only
	// resumes when BOTH are back under 33 C / 50 C. On the HIGH_* profiles the SoC branch trips first.
	ShowToast(Config.bThermalGateEnabled
		? TEXT("Gate Termico ATIVO (pausa em Tbat>=41 C ou Tsoc>=72 C; retoma em <=33 C e <=50 C)")
		: TEXT("Gate Termico DESATIVADO"));
}

void AKPIBenchActor::CycleWiFiBand()
{
	if (Config.Band == EWiFiBand::Band_2_4GHz) Config.Band = EWiFiBand::Band_5GHz;
	else if (Config.Band == EWiFiBand::Band_5GHz) Config.Band = EWiFiBand::Band_6GHz;
	else Config.Band = EWiFiBand::Band_2_4GHz;

	ShowToast(FString::Printf(TEXT("Banda Wi-Fi alterada para: %s"), *KPIHelpers::BandToString(Config.Band)));
}

void AKPIBenchActor::ToggleBackhaul()
{
	if (UKPILANInterfaceModule* Lan = Cast<UKPILANInterfaceModule>(FindModuleBySlot(EKPISetupModuleSlot::LANInterface)))
	{
		if (!Lan->IsCoupled())
		{
			Lan->SetCoupled(true);
		}
		Lan->bUse25GbE = !Lan->bUse25GbE;
		Config.ActivePreset = EKPIPreset::Custom;
		RebuildConfigFromModules();
		ShowToast(Config.bUse25GbEBackhaul
			? TEXT("Interface LAN: 2.5GbE (teto 2350 Mbps)")
			: TEXT("Interface LAN: 1GbE (teto 940 Mbps)"));
	}
}

void AKPIBenchActor::AdjustAttenuation(float DeltaDB)
{
	if (Config.bAPInsideBox)
	{
		ShowToast(TEXT("Atenuador inativo: mova o AP para fora [P] primeiro!"));
		return;
	}
	if (UKPIRFAttenuatorModule* Atten = Cast<UKPIRFAttenuatorModule>(FindModuleBySlot(EKPISetupModuleSlot::RFAttenuator)))
	{
		if (!Atten->IsCoupled())
		{
			Atten->SetCoupled(true);
		}
		Atten->bAutoRvRSweep = false;
		Atten->AttenuationDB = FMath::Clamp(Atten->AttenuationDB + DeltaDB, 0.0f, 95.0f);
		RebuildConfigFromModules();
		ShowToast(FString::Printf(TEXT("Atenuacao RF ajustada para %.0f dB"), Config.AttenuationDB), 2.5f);
	}
}

void AKPIBenchActor::ToggleAutoRvRSweep()
{
	if (Config.bAPInsideBox)
	{
		ShowToast(TEXT("Varredura RvR exige AP fora da caixa [P] ou Preset [4]!"));
		return;
	}
	if (UKPIRFAttenuatorModule* Atten = Cast<UKPIRFAttenuatorModule>(FindModuleBySlot(EKPISetupModuleSlot::RFAttenuator)))
	{
		if (!Atten->IsCoupled())
		{
			Atten->SetCoupled(true);
		}
		Atten->bAutoRvRSweep = !Atten->bAutoRvRSweep;
		RebuildConfigFromModules();
		// The sweep grid is band-adaptive (section M3): 0->60 dB at 40 MHz, 0->50 dB at 160 MHz.
		// Read the ceiling from the model so this text cannot drift away from the real schedule.
		ShowToast(Atten->bAutoRvRSweep
			? FString::Printf(TEXT("Varredura RvR Automatica INICIADA (0 -> %.0f dB em %s)"),
				FKPIThermoRFModel::GetRvRMaxAttenuationDB(Config.Band),
				*KPIHelpers::BandToString(Config.Band))
			: FString(TEXT("Varredura RvR Automatica PAUSADA")));
	}
}

void AKPIBenchActor::ToggleXRayLid()
{
	Config.bXRayLid = !Config.bXRayLid;
	ShowToast(Config.bXRayLid ? TEXT("Tampa transparente ABERTA (removida)") : TEXT("Tampa transparente FECHADA (vedacao RF ativa)"));
}

void AKPIBenchActor::CycleTimeScale()
{
	if (Config.TimeScale < 4.0f) Config.TimeScale = 5.0f;
	else if (Config.TimeScale < 15.0f) Config.TimeScale = 20.0f;
	else Config.TimeScale = 1.0f;
	ShowToast(FString::Printf(TEXT("Velocidade da simulacao: %.0fx"), Config.TimeScale), 2.5f);
}

void AKPIBenchActor::CycleDUTProfile(int32 Direction)
{
	if (UKPIDUTModule* DUT = Cast<UKPIDUTModule>(FindModuleBySlot(EKPISetupModuleSlot::DUT)))
	{
		if (!DUT->IsCoupled())
		{
			DUT->SetCoupled(true);
		}
		DUT->CycleProfile(Direction);
		RebuildConfigFromModules();
		SimModel.Reset(Config);

		const FKPIDUTProfile& D = Config.ActiveDUT;
		ShowToast(FString::Printf(TEXT("DUT [%d/%d]: %s (%s | %s | %s | %dGB | Root:%s)"),
			DUT->GetActiveProfileIndex() + 1, FMath::Max(1, DUT->GetProfileCount()),
			*D.ProfileId, *D.Tier, *D.SoCFamily, *D.HWPhase, D.RamGB,
			D.bRootAvailable ? TEXT("Sim") : TEXT("Nao/uhubctl")), 5.5f);
	}
}

void AKPIBenchActor::ResetSimulation()
{
	// The CSV buffer deliberately survives a reset: replicates accumulate in one file,
	// told apart by run_index, which is what a Gage R&R study needs. [C] exports them all.
	RebuildConfigFromModules();
	SimModel.Reset(Config);
	ShowToast(FString::Printf(TEXT("Nova rodada #%d (novo sorteio de fixture e ambiente). CSV acumula as rodadas: %d linhas."),
		SimModel.GetRunIndex(), CSVLogger.GetBufferedRows()), 5.0f);
}

FString AKPIBenchActor::ExportCSVNow()
{
	const FString SavedPath = CSVLogger.FlushToDisk();
	if (!SavedPath.IsEmpty())
	{
		ShowToast(FString::Printf(TEXT("CSV WINTER salvo (%d linhas): %s"), CSVLogger.GetBufferedRows(), *SavedPath), 6.0f);
	}
	else
	{
		ShowToast(TEXT("Falha ao salvar CSV WINTER!"));
	}
	return SavedPath;
}
