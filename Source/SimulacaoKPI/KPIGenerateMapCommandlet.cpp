#include "KPIGenerateMapCommandlet.h"
#include "SimulacaoKPI.h"
#include "KPIBenchActor.h"
#include "KPIGameMode.h"

#if WITH_EDITOR
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/RectLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/RectLightComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "AssetImportTask.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "FileHelpers.h"

namespace
{
	void CreateAndSaveTranslucentGlassMaterial()
	{
		const FString MatPkgName = TEXT("/Game/Meshes/M_ShieldBox_GlassLid");
		const FString MatFilePath = FPackageName::LongPackageNameToFilename(MatPkgName, FPackageName::GetAssetPackageExtension());
		IFileManager::Get().Delete(*MatFilePath, false, true, true);

		UPackage* MatPkg = CreatePackage(*MatPkgName);
		if (!MatPkg)
		{
			return;
		}

		UMaterial* GlassMat = NewObject<UMaterial>(MatPkg, TEXT("M_ShieldBox_GlassLid"), RF_Public | RF_Standalone);
		GlassMat->BlendMode = BLEND_Translucent;
		GlassMat->TwoSided = true;
		GlassMat->TranslucencyLightingMode = TLM_Surface;

		UMaterialExpressionConstant3Vector* ColorExpr = NewObject<UMaterialExpressionConstant3Vector>(GlassMat);
		ColorExpr->Constant = FLinearColor(0.55f, 0.85f, 1.0f);
		GlassMat->GetExpressionCollection().AddExpression(ColorExpr);
		GlassMat->GetEditorOnlyData()->BaseColor.Expression = ColorExpr;

		UMaterialExpressionConstant* OpacityExpr = NewObject<UMaterialExpressionConstant>(GlassMat);
		OpacityExpr->R = 0.22f;
		GlassMat->GetExpressionCollection().AddExpression(OpacityExpr);
		GlassMat->GetEditorOnlyData()->Opacity.Expression = OpacityExpr;

		UMaterialExpressionConstant* RoughExpr = NewObject<UMaterialExpressionConstant>(GlassMat);
		RoughExpr->R = 0.08f;
		GlassMat->GetExpressionCollection().AddExpression(RoughExpr);
		GlassMat->GetEditorOnlyData()->Roughness.Expression = RoughExpr;

		GlassMat->PreEditChange(nullptr);
		GlassMat->PostEditChange();

		IFileManager::Get().MakeDirectory(*FPaths::GetPath(MatFilePath), true);
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		SaveArgs.SaveFlags = SAVE_NoError;
		UPackage::SavePackage(MatPkg, GlassMat, *MatFilePath, SaveArgs);
		UE_LOG(LogKPISim, Display, TEXT("Saved translucent glass material: %s"), *MatFilePath);
	}

	bool BuildAndSaveLabMap(const FString& PackageName, const FString& MapName, bool bCreateABSetup)
	{
		const FString FilePath = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetMapPackageExtension());
		IFileManager::Get().Delete(*FilePath, false, true, true);

		UPackage* Package = CreatePackage(*PackageName);
		if (!Package)
		{
			UE_LOG(LogKPISim, Error, TEXT("Failed to create map package %s"), *PackageName);
			return false;
		}

		UWorld* NewWorld = UWorld::CreateWorld(EWorldType::Editor, false, *MapName, Package);
		if (!NewWorld)
		{
			UE_LOG(LogKPISim, Error, TEXT("Failed to create UWorld %s"), *MapName);
			return false;
		}

		NewWorld->SetFlags(RF_Public | RF_Standalone);

		if (AWorldSettings* WS = NewWorld->GetWorldSettings())
		{
			WS->DefaultGameMode = AKPIGameMode::StaticClass();
		}

		// Bright Enlarged RF Laboratory Lighting Rig (6 Overhead LED RectLights + Front Soft Fill + SkyLight + Exposure Lock)
		const TArray<FVector> CeilingLightLocs = {
			FVector(-260.0f, -140.0f, 342.0f),
			FVector(   0.0f, -140.0f, 342.0f),
			FVector( 260.0f, -140.0f, 342.0f),
			FVector(-260.0f,  140.0f, 342.0f),
			FVector(   0.0f,  140.0f, 342.0f),
			FVector( 260.0f,  140.0f, 342.0f)
		};

		for (int32 i = 0; i < CeilingLightLocs.Num(); ++i)
		{
			if (ARectLight* Panel = NewWorld->SpawnActor<ARectLight>(CeilingLightLocs[i], FRotator(-90.0f, 0.0f, 0.0f)))
			{
				Panel->SetActorLabel(FString::Printf(TEXT("Lab_CeilingLight_%d"), i + 1));
				if (URectLightComponent* RC = Panel->RectLightComponent)
				{
					RC->SetIntensityUnits(ELightUnits::Candelas);
					RC->SetIntensity(24.0f);
					RC->SetLightColor(FLinearColor(0.95f, 0.98f, 1.0f));
					RC->SetSourceWidth(120.0f);
					RC->SetSourceHeight(65.0f);
					RC->SetAttenuationRadius(1100.0f);
					RC->SetBarnDoorAngle(88.0f);
					RC->SetCastShadows(true);
				}
			}
		}

		// Front soft fill light so interior of Shield Box(es) & pyramidal foam are clearly visible
		if (ARectLight* FrontFill = NewWorld->SpawnActor<ARectLight>(FVector(0.0f, -290.0f, 220.0f), FRotator(-22.0f, 90.0f, 0.0f)))
		{
			FrontFill->SetActorLabel(TEXT("Lab_FrontFillLight"));
			if (URectLightComponent* RC = FrontFill->RectLightComponent)
			{
				RC->SetIntensityUnits(ELightUnits::Candelas);
				RC->SetIntensity(12.0f);
				RC->SetLightColor(FLinearColor(0.96f, 0.98f, 1.0f));
				RC->SetSourceWidth(280.0f);
				RC->SetSourceHeight(110.0f);
				RC->SetAttenuationRadius(1100.0f);
				RC->SetCastShadows(false);
			}
		}

		if (ASkyLight* Sky = NewWorld->SpawnActor<ASkyLight>(FVector(0.0f, 0.0f, 280.0f), FRotator::ZeroRotator))
		{
			Sky->SetActorLabel(TEXT("Lab_SkyLight"));
			if (USkyLightComponent* SC = Sky->GetLightComponent())
			{
				SC->SetIntensity(2.4f);
				SC->SetLightColor(FLinearColor(0.90f, 0.94f, 1.0f));
				SC->bRealTimeCapture = true;
				SC->SetLowerHemisphereColor(FLinearColor(0.58f, 0.62f, 0.66f));
				SC->bLowerHemisphereIsBlack = false;
			}
		}

		if (APostProcessVolume* PPV = NewWorld->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			PPV->SetActorLabel(TEXT("Lab_ExposureVolume"));
			PPV->bUnbound = true;
			PPV->Settings.bOverride_AutoExposureMethod = true;
			PPV->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
			PPV->Settings.bOverride_AutoExposureMinBrightness = true;
			PPV->Settings.AutoExposureMinBrightness = 0.85f;
			PPV->Settings.bOverride_AutoExposureMaxBrightness = true;
			PPV->Settings.AutoExposureMaxBrightness = 1.15f;
			PPV->Settings.bOverride_AutoExposureBias = true;
			PPV->Settings.AutoExposureBias = 0.45f;
		}

		// Independent editable lab environment actors sized for the enlarged 11.0 x 8.4 x 3.6 m lab
		auto SpawnLabProp = [&](const TCHAR* AssetPath, const FString& Label, const FVector& Loc, const FRotator& Rot = FRotator::ZeroRotator)
		{
			if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, AssetPath))
			{
				if (AStaticMeshActor* Prop = NewWorld->SpawnActor<AStaticMeshActor>(Loc, Rot))
				{
					Prop->SetMobility(EComponentMobility::Movable);
					if (UStaticMeshComponent* SMC = Prop->GetStaticMeshComponent())
					{
						SMC->SetStaticMesh(Mesh);
					}
					Prop->SetActorLabel(Label);
				}
			}
		};

		SpawnLabProp(TEXT("/Game/Meshes/SM_LabShell.SM_LabShell"),           TEXT("Lab_Shell"),      FVector(0.0f, 0.0f, 0.0f));
		SpawnLabProp(TEXT("/Game/Meshes/SM_LabWhiteboard.SM_LabWhiteboard"), TEXT("Lab_Whiteboard"), FVector(0.0f, 412.0f, 195.0f));
		SpawnLabProp(TEXT("/Game/Meshes/SM_LabRFRack.SM_LabRFRack"),         TEXT("Lab_RFRack_L"),   FVector(-380.0f, 355.0f, 0.0f));
		SpawnLabProp(TEXT("/Game/Meshes/SM_LabCabinet.SM_LabCabinet"),       TEXT("Lab_Cabinet_R"),  FVector(380.0f, 360.0f, 0.0f));

		const TArray<FVector> LedPanelLocs = {
			FVector(-260.0f, -140.0f, 360.0f),
			FVector(   0.0f, -140.0f, 360.0f),
			FVector( 260.0f, -140.0f, 360.0f),
			FVector(-260.0f,  140.0f, 360.0f),
			FVector(   0.0f,  140.0f, 360.0f),
			FVector( 260.0f,  140.0f, 360.0f)
		};
		for (int32 i = 0; i < LedPanelLocs.Num(); ++i)
		{
			SpawnLabProp(TEXT("/Game/Meshes/SM_LabLED_Panel.SM_LabLED_Panel"), FString::Printf(TEXT("Lab_LEDPanel_%d"), i + 1), LedPanelLocs[i]);
		}

		// Spawn single bench OR side-by-side A/B benches
		if (bCreateABSetup)
		{
			if (AKPIBenchActor* BenchA = NewWorld->SpawnActor<AKPIBenchActor>(AKPIBenchActor::StaticClass(), FVector(-165.0f, 0.0f, 0.0f), FRotator::ZeroRotator))
			{
				BenchA->InitialPreset = EKPIPreset::Baseline;
				BenchA->BenchLabel = TEXT("SETUP A - BASELINE");
				BenchA->SetActorLabel(TEXT("SetupA_Baseline"));
			}
			if (AKPIBenchActor* BenchB = NewWorld->SpawnActor<AKPIBenchActor>(AKPIBenchActor::StaticClass(), FVector(165.0f, 0.0f, 0.0f), FRotator::ZeroRotator))
			{
				BenchB->InitialPreset = EKPIPreset::Phase2_Hardware;
				BenchB->BenchLabel = TEXT("SETUP B - OTIMIZADO FASE 2");
				BenchB->SetActorLabel(TEXT("SetupB_Otimizado"));
			}
			NewWorld->SpawnActor<APlayerStart>(FVector(0.0f, -345.0f, 198.0f), FRotator(-16.0f, 90.0f, 0.0f));
		}
		else
		{
			if (AKPIBenchActor* Bench = NewWorld->SpawnActor<AKPIBenchActor>(AKPIBenchActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator))
			{
				Bench->InitialPreset = EKPIPreset::Baseline;
				Bench->BenchLabel = TEXT("BANCADA KPI Wi-Fi");
				Bench->SetActorLabel(TEXT("Bancada_KPI_WiFi"));
			}
			NewWorld->SpawnActor<APlayerStart>(FVector(0.0f, -172.0f, 146.0f), FRotator(-15.0f, 90.0f, 0.0f));
		}

		IFileManager::Get().MakeDirectory(*FPaths::GetPath(FilePath), true);

		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		SaveArgs.SaveFlags = SAVE_NoError;

		const bool bSaved = UPackage::SavePackage(Package, NewWorld, *FilePath, SaveArgs);
		NewWorld->DestroyWorld(false);

		if (!bSaved)
		{
			UE_LOG(LogKPISim, Error, TEXT("Failed to save map to %s"), *FilePath);
			return false;
		}

		UE_LOG(LogKPISim, Display, TEXT("Map successfully generated and saved to: %s"), *FilePath);
		return true;
	}
}
#endif

int32 UKPIGenerateMapCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	// 1. Auto-import all Blender FBX models from Assets3D/fbx/ into /Game/Meshes/
	const FString FbxDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Assets3D/fbx"));
	TArray<FString> FbxFiles;
	IFileManager::Get().FindFiles(FbxFiles, *(FbxDir / TEXT("*.fbx")), true, false);

	if (FbxFiles.Num() > 0)
	{
		IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
		TArray<UAssetImportTask*> Tasks;

		for (const FString& FileName : FbxFiles)
		{
			UAssetImportTask* Task = NewObject<UAssetImportTask>();
			Task->Filename = FbxDir / FileName;
			Task->DestinationPath = TEXT("/Game/Meshes");
			Task->DestinationName = FPaths::GetBaseFilename(FileName);
			Task->bReplaceExisting = true;
			Task->bAutomated = true;
			Task->bSave = true;

			UFbxImportUI* ImportUI = NewObject<UFbxImportUI>();
			ImportUI->bImportMesh = true;
			ImportUI->bImportMaterials = true;
			ImportUI->bImportTextures = false;
			ImportUI->bImportAnimations = false;
			ImportUI->MeshTypeToImport = FBXIT_StaticMesh;
			if (ImportUI->StaticMeshImportData)
			{
				ImportUI->StaticMeshImportData->bCombineMeshes = true;
				ImportUI->StaticMeshImportData->bAutoGenerateCollision = false;
				ImportUI->StaticMeshImportData->ImportUniformScale = 1.0f;
			}
			Task->Options = ImportUI;
			Tasks.Add(Task);
		}

		UE_LOG(LogKPISim, Display, TEXT("Importing %d FBX assets from %s into /Game/Meshes ..."), Tasks.Num(), *FbxDir);
		AssetTools.ImportAssetTasks(Tasks);
	}

	// 2. Create translucent glass material for the Shield Box lid
	CreateAndSaveTranslucentGlassMaterial();

	// 3. Generate BOTH maps: Single-Bench Lab + Side-by-Side A/B Comparison Lab
	const bool bSingleOk = BuildAndSaveLabMap(TEXT("/Game/Maps/L_Bancada_KPI_WiFi"), TEXT("L_Bancada_KPI_WiFi"), false);
	const bool bABOk     = BuildAndSaveLabMap(TEXT("/Game/Maps/L_Laboratorio_AB_KPI_WiFi"), TEXT("L_Laboratorio_AB_KPI_WiFi"), true);

	return (bSingleOk && bABOk) ? 0 : 1;
#else
	return 1;
#endif
}
