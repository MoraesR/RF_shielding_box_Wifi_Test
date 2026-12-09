#include "KPIGameMode.h"
#include "KPIHUD.h"
#include "KPIPlayerController.h"
#include "KPIBenchActor.h"
#include "GameFramework/SpectatorPawn.h"
#include "Kismet/GameplayStatics.h"

AKPIGameMode::AKPIGameMode()
{
	HUDClass = AKPIHUD::StaticClass();
	PlayerControllerClass = AKPIPlayerController::StaticClass();
	DefaultPawnClass = ASpectatorPawn::StaticClass();
}

void AKPIGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Ensure a BenchActor always exists even if launched on an empty map
	if (!UGameplayStatics::GetActorOfClass(GetWorld(), AKPIBenchActor::StaticClass()))
	{
		GetWorld()->SpawnActor<AKPIBenchActor>(AKPIBenchActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	}
}
