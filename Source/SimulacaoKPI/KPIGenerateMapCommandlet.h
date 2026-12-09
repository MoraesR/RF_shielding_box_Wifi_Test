#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "KPIGenerateMapCommandlet.generated.h"

UCLASS()
class SIMULACAOKPI_API UKPIGenerateMapCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
