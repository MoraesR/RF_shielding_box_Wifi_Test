#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "KPIPlayerController.generated.h"

class AKPIBenchActor;

UCLASS()
class SIMULACAOKPI_API AKPIPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AKPIPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	AKPIBenchActor* GetActiveBench();
	void GetAllBenches(TArray<AKPIBenchActor*>& OutBenches);
	int32 GetActiveBenchIndex() const { return ActiveBenchIndex; }

private:
	void RefreshBenches();
	void OnSwitchBench();
	void OnToggleMouseLock();
	void OnLeftMouseClick();

	void OnPreset1();
	void OnPreset2();
	void OnPreset3();
	void OnPreset4();
	void OnToggleAP();
	void OnToggleUSB();
	void OnToggleUSB3EMI();
	void OnToggleFans();
	void OnToggleFixture();
	void OnToggleGate();
	void OnCycleBand();
	void OnToggleBackhaul();
	void OnAttenDown();
	void OnAttenUp();
	void OnToggleRvR();
	void OnToggleLid();
	void OnCycleTimeScale();
	void OnPrevDUT();
	void OnNextDUT();
	void OnPrevModule();
	void OnNextModule();
	void OnToggleSelectedModule();
	void OnExportCSV();
	void OnResetSim();

	UPROPERTY()
	TArray<TWeakObjectPtr<AKPIBenchActor>> Benches;

	int32 ActiveBenchIndex = 0;
	bool bMouseLookEnabled = true;
};
