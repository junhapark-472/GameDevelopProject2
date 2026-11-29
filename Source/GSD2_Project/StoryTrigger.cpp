#include "StoryTrigger.h"
#include "StoryEvent.h"
#include "GSD2FunctionLibrary.h"
#include "InventoryComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

AStoryTrigger::AStoryTrigger()
{
	PrimaryActorTick.bCanEverTick = true;

	// 라인 트레이스(Visibility)만 막는 상자: 플레이어 이동은 막지 않는다
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(20.f, 20.f, 20.f));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	PromptText = FText::FromString(TEXT("조사하기"));
}

void AStoryTrigger::BeginPlay()
{
	Super::BeginPlay();

	if (bPlayOnOverlap)
	{
		// 겹침 방식: 조준(Visibility)은 무시하고 플레이어(Pawn)와 겹치면 이벤트 (06강)
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		Box->OnComponentBeginOverlap.AddDynamic(this, &AStoryTrigger::OnBoxBeginOverlap);
	}
}

bool AStoryTrigger::IsActive() const
{
	if (bUsed) return false;
	if (!UGSD2FunctionLibrary::HasProgressFlag(this, RequiredFlag)) return false;
	if (!DoneFlag.IsNone() && UGSD2FunctionLibrary::HasProgressFlag(this, DoneFlag)) return false;
	return true;
}

void AStoryTrigger::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 조사할 수 없는 동안에는 조준되지 않게 충돌을 끈다
	const ECollisionEnabled::Type Wanted = IsActive() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision;
	if (Box->GetCollisionEnabled() != Wanted)
	{
		Box->SetCollisionEnabled(Wanted);
	}

	// 자동 시작은 플레이어가 자유롭게 움직일 수 있을 때만 (인벤토리나 다른 대사가 닫힌 뒤)
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (bAutoPlay && IsActive() && PC && !PC->IsMoveInputIgnored())
	{
		StartEvent(UGameplayStatics::GetPlayerPawn(this, 0));
	}
}

void AStoryTrigger::Interact_Implementation(AActor* Interactor)
{
	if (bPlayOnOverlap || bAutoPlay) return;

	StartEvent(Interactor);
}

void AStoryTrigger::OnBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// 플레이어 캐릭터가 들어왔을 때만
	if (OtherActor && OtherActor == UGameplayStatics::GetPlayerPawn(this, 0))
	{
		StartEvent(OtherActor);
	}
}

void AStoryTrigger::StartEvent(AActor* Interactor)
{
	if (!IsActive()) return;

	// 필요한 아이템이 없으면 안내 이벤트만 (다시 시도할 수 있게 사용 처리 안 함)
	if (!RequiredItemID.IsNone())
	{
		const APawn* Pawn = Cast<APawn>(Interactor);
		const UInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
		if (!Inventory || !Inventory->HasItem(RequiredItemID))
		{
			if (MissingItemEvent)
			{
				MissingItemEvent->Play();
			}
			return;
		}
	}

	if (!bRepeatable)
	{
		bUsed = true;
	}
	if (EventToPlay)
	{
		EventToPlay->Play();
	}
}

FText AStoryTrigger::GetPromptText() const
{
	if (bPlayOnOverlap || bAutoPlay) return FText::GetEmpty();
	return IsActive() ? PromptText : FText::GetEmpty();
}
