#include "PropAdjuster.h"
#include "Kismet/GameplayStatics.h"

APropAdjuster::APropAdjuster()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void APropAdjuster::BeginPlay()
{
	Super::BeginPlay();

	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(this, AActor::StaticClass(), FoundActors);
	for (AActor* Actor : FoundActors)
	{
		if (!Actor || !Actor->GetRootComponent()) continue;

		if (const FVector* Offset = MoveOffsets.Find(Actor->GetFName()))
		{
			// 맵에 고정(Static)으로 놓인 물건은 움직일 수 있게 바꾼 뒤 옮긴다
			Actor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			Actor->AddActorWorldOffset(*Offset);
		}

		// 숨기기: 보이지 않게 + 조준·충돌도 끈다
		if (HideActorNames.Contains(Actor->GetFName()))
		{
			Actor->SetActorHiddenInGame(true);
			Actor->SetActorEnableCollision(false);
		}
	}
}
