#include "KPIPlayerController.h"
#include "KPIBenchActor.h"
#include "KPIHUD.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"

AKPIPlayerController::AKPIPlayerController()
{
	bShowMouseCursor = false;
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;
}

void AKPIPlayerController::BeginPlay()
{
	Super::BeginPlay();

	bMouseLookEnabled = true;
	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());

	RefreshBenches();

	if (APawn* ControlledPawn = GetPawn())
	{
		// Frame both benches cleanly in A/B map, or close-up hero shot in single-bench map
		const bool bIsABMap = (Benches.Num() >= 2);
		const FVector StartLoc = bIsABMap ? FVector(0.0f, -345.0f, 198.0f) : FVector(0.0f, -172.0f, 146.0f);
		const FVector LookTarget = FVector(0.0f, 0.0f, 102.0f);
		const FRotator StartRot = UKismetMathLibrary::FindLookAtRotation(StartLoc, LookTarget);
		ControlledPawn->SetActorLocation(StartLoc);
		SetControlRotation(StartRot);
	}
}

void AKPIPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (!InputComponent)
	{
		return;
	}

	InputComponent->BindKey(EKeys::One, IE_Pressed, this, &AKPIPlayerController::OnPreset1);
	InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AKPIPlayerController::OnPreset2);
	InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AKPIPlayerController::OnPreset3);
	InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AKPIPlayerController::OnPreset4);
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AKPIPlayerController::OnSwitchBench);

	InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AKPIPlayerController::OnToggleAP);
	InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AKPIPlayerController::OnToggleMouseLock);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AKPIPlayerController::OnLeftMouseClick);
	InputComponent->BindKey(EKeys::U, IE_Pressed, this, &AKPIPlayerController::OnToggleUSB);
	InputComponent->BindKey(EKeys::I, IE_Pressed, this, &AKPIPlayerController::OnToggleUSB3EMI);
	InputComponent->BindKey(EKeys::F, IE_Pressed, this, &AKPIPlayerController::OnToggleFans);
	InputComponent->BindKey(EKeys::H, IE_Pressed, this, &AKPIPlayerController::OnToggleFixture);
	InputComponent->BindKey(EKeys::G, IE_Pressed, this, &AKPIPlayerController::OnToggleGate);
	InputComponent->BindKey(EKeys::B, IE_Pressed, this, &AKPIPlayerController::OnCycleBand);
	InputComponent->BindKey(EKeys::N, IE_Pressed, this, &AKPIPlayerController::OnToggleBackhaul);
	InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &AKPIPlayerController::OnAttenDown);
	InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AKPIPlayerController::OnAttenUp);
	InputComponent->BindKey(EKeys::V, IE_Pressed, this, &AKPIPlayerController::OnToggleRvR);
	InputComponent->BindKey(EKeys::X, IE_Pressed, this, &AKPIPlayerController::OnToggleLid);
	InputComponent->BindKey(EKeys::T, IE_Pressed, this, &AKPIPlayerController::OnCycleTimeScale);
	InputComponent->BindKey(EKeys::J, IE_Pressed, this, &AKPIPlayerController::OnPrevDUT);
	InputComponent->BindKey(EKeys::K, IE_Pressed, this, &AKPIPlayerController::OnNextDUT);
	InputComponent->BindKey(EKeys::LeftBracket, IE_Pressed, this, &AKPIPlayerController::OnPrevModule);
	InputComponent->BindKey(EKeys::RightBracket, IE_Pressed, this, &AKPIPlayerController::OnNextModule);
	InputComponent->BindKey(EKeys::O, IE_Pressed, this, &AKPIPlayerController::OnToggleSelectedModule);
	InputComponent->BindKey(EKeys::C, IE_Pressed, this, &AKPIPlayerController::OnExportCSV);
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AKPIPlayerController::OnResetSim);
}

void AKPIPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	// Free WASD + Mouse navigation across the laboratory
	if (bMouseLookEnabled || IsInputKeyDown(EKeys::RightMouseButton))
	{
		float MouseDX = 0.0f;
		float MouseDY = 0.0f;
		GetInputMouseDelta(MouseDX, MouseDY);
		AddYawInput(MouseDX * 0.55f);
		AddPitchInput(-MouseDY * 0.55f);
	}

	if (APawn* P = GetPawn())
	{
		const FRotator Rot = GetControlRotation();
		const FVector Fwd = FRotationMatrix(Rot).GetUnitAxis(EAxis::X);
		const FVector Right = FRotationMatrix(Rot).GetUnitAxis(EAxis::Y);
		const FVector Up = FVector::UpVector;

		FVector Move = FVector::ZeroVector;
		if (IsInputKeyDown(EKeys::W)) Move += Fwd;
		if (IsInputKeyDown(EKeys::S)) Move -= Fwd;
		if (IsInputKeyDown(EKeys::D)) Move += Right;
		if (IsInputKeyDown(EKeys::A)) Move -= Right;
		if (IsInputKeyDown(EKeys::SpaceBar)) Move += Up;
		if (IsInputKeyDown(EKeys::LeftControl)) Move -= Up;

		if (!Move.IsNearlyZero())
		{
			const float Speed = IsInputKeyDown(EKeys::LeftShift) ? 320.0f : 165.0f;
			P->AddActorWorldOffset(Move.GetSafeNormal() * Speed * DeltaTime);
		}
	}
}

void AKPIPlayerController::RefreshBenches()
{
	Benches.Reset();
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AKPIBenchActor::StaticClass(), Found);
	Found.Sort([](const AActor& A, const AActor& B)
	{
		return A.GetActorLocation().X < B.GetActorLocation().X;
	});
	for (AActor* A : Found)
	{
		if (AKPIBenchActor* B = Cast<AKPIBenchActor>(A))
		{
			Benches.Add(B);
		}
	}
	if (ActiveBenchIndex >= Benches.Num())
	{
		ActiveBenchIndex = 0;
	}
}

AKPIBenchActor* AKPIPlayerController::GetActiveBench()
{
	if (Benches.Num() == 0 || !Benches.IsValidIndex(ActiveBenchIndex) || !Benches[ActiveBenchIndex].IsValid())
	{
		RefreshBenches();
	}
	return Benches.IsValidIndex(ActiveBenchIndex) ? Benches[ActiveBenchIndex].Get() : nullptr;
}

void AKPIPlayerController::GetAllBenches(TArray<AKPIBenchActor*>& OutBenches)
{
	OutBenches.Reset();
	if (Benches.Num() == 0)
	{
		RefreshBenches();
	}
	for (const TWeakObjectPtr<AKPIBenchActor>& Ptr : Benches)
	{
		if (Ptr.IsValid())
		{
			OutBenches.Add(Ptr.Get());
		}
	}
}

void AKPIPlayerController::OnSwitchBench()
{
	RefreshBenches();
	if (Benches.Num() >= 2)
	{
		ActiveBenchIndex = (ActiveBenchIndex + 1) % Benches.Num();
	}
}

void AKPIPlayerController::OnToggleMouseLock()
{
	bMouseLookEnabled = !bMouseLookEnabled;
	bShowMouseCursor = !bMouseLookEnabled;
	if (bMouseLookEnabled)
	{
		SetInputMode(FInputModeGameOnly());
	}
	else
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
	}
}

void AKPIPlayerController::OnLeftMouseClick()
{
	if (bMouseLookEnabled)
	{
		return;
	}
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (GetMousePosition(MouseX, MouseY))
	{
		if (AKPIHUD* KpiHud = Cast<AKPIHUD>(GetHUD()))
		{
			KpiHud->HandleMouseClick(FVector2D(MouseX, MouseY));
		}
	}
}

void AKPIPlayerController::OnPreset1() { if (AKPIBenchActor* B = GetActiveBench()) B->ApplyPreset(EKPIPreset::Baseline); }
void AKPIPlayerController::OnPreset2() { if (AKPIBenchActor* B = GetActiveBench()) B->ApplyPreset(EKPIPreset::Phase1_Immediate); }
void AKPIPlayerController::OnPreset3() { if (AKPIBenchActor* B = GetActiveBench()) B->ApplyPreset(EKPIPreset::Phase2_Hardware); }
void AKPIPlayerController::OnPreset4() { if (AKPIBenchActor* B = GetActiveBench()) B->ApplyPreset(EKPIPreset::Phase3_WINTER); }
void AKPIPlayerController::OnToggleAP() { if (AKPIBenchActor* B = GetActiveBench()) B->ToggleAPPosition(); }
void AKPIPlayerController::OnToggleUSB() { if (AKPIBenchActor* B = GetActiveBench()) B->ToggleUSBCharging(); }
void AKPIPlayerController::OnToggleUSB3EMI() { if (AKPIBenchActor* B = GetActiveBench()) B->ToggleUSB3Interference(); }
void AKPIPlayerController::OnToggleFans() { if (AKPIBenchActor* B = GetActiveBench()) B->ToggleHoneycombFans(); }
void AKPIPlayerController::OnToggleFixture() { if (AKPIBenchActor* B = GetActiveBench()) B->ToggleFixture(); }
void AKPIPlayerController::OnToggleGate() { if (AKPIBenchActor* B = GetActiveBench()) B->ToggleThermalGate(); }
void AKPIPlayerController::OnCycleBand() { if (AKPIBenchActor* B = GetActiveBench()) B->CycleWiFiBand(); }
void AKPIPlayerController::OnToggleBackhaul() { if (AKPIBenchActor* B = GetActiveBench()) B->ToggleBackhaul(); }
void AKPIPlayerController::OnAttenDown() { if (AKPIBenchActor* B = GetActiveBench()) B->AdjustAttenuation(-5.0f); }
void AKPIPlayerController::OnAttenUp() { if (AKPIBenchActor* B = GetActiveBench()) B->AdjustAttenuation(5.0f); }
void AKPIPlayerController::OnToggleRvR() { if (AKPIBenchActor* B = GetActiveBench()) B->ToggleAutoRvRSweep(); }
void AKPIPlayerController::OnToggleLid() { if (AKPIBenchActor* B = GetActiveBench()) B->ToggleXRayLid(); }
void AKPIPlayerController::OnCycleTimeScale() { if (AKPIBenchActor* B = GetActiveBench()) B->CycleTimeScale(); }
void AKPIPlayerController::OnPrevDUT() { if (AKPIBenchActor* B = GetActiveBench()) B->CycleDUTProfile(-1); }
void AKPIPlayerController::OnNextDUT() { if (AKPIBenchActor* B = GetActiveBench()) B->CycleDUTProfile(+1); }
void AKPIPlayerController::OnPrevModule() { if (AKPIBenchActor* B = GetActiveBench()) B->CycleSelectedModule(-1); }
void AKPIPlayerController::OnNextModule() { if (AKPIBenchActor* B = GetActiveBench()) B->CycleSelectedModule(+1); }
void AKPIPlayerController::OnToggleSelectedModule() { if (AKPIBenchActor* B = GetActiveBench()) B->ToggleSelectedModuleCoupling(); }
void AKPIPlayerController::OnExportCSV() { if (AKPIBenchActor* B = GetActiveBench()) B->ExportCSVNow(); }
void AKPIPlayerController::OnResetSim() { if (AKPIBenchActor* B = GetActiveBench()) B->ResetSimulation(); }
