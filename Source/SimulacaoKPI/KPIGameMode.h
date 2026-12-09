#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "KPIGameMode.generated.h"

UCLASS()
class SIMULACAOKPI_API AKPIGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AKPIGameMode();
	virtual void BeginPlay() override;
};
