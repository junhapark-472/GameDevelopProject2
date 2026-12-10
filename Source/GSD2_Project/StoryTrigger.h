#pragma once

#include "CoreMinimal.h"
#include "InteractableBase.h"
#include "GuideWidget.h"
#include "StoryTrigger.generated.h"

class AStoryEvent;
class UBoxComponent;
class UPrimitiveComponent;

// 이야기 이벤트를 시작하는 지점
// - 기본: F 로 조사 (출입문, CCTV, 호출 벨, 휴대폰 보관함 등)
// - bPlayOnOverlap: 플레이어가 상자 안에 들어오면 시작 (06강 OnBeginOverlap, 예: 이동 제한 구역)
// - bAutoPlay: 조건(RequiredFlag)이 되는 순간 저절로 시작 (예: 휴대폰 + 보조배터리 결합 직후)
// - RequiredFlag 가 있어야 나타나고, DoneFlag 가 생기면 사라진다
UCLASS()
class GSD2_PROJECT_API AStoryTrigger : public AInteractableBase
{
	GENERATED_BODY()

public:
	AStoryTrigger();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetPromptText() const override;

	// 지금 시작할 수 있는지
	bool IsActive() const;

	// 조준 / 겹침 범위
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story")
	TObjectPtr<UBoxComponent> Box;

	// 이 진행 표시가 있어야 나타남 (비우면 처음부터)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	FName RequiredFlag;

	// 이 진행 표시가 생기면 사라짐 (보통 EventToPlay 의 FinishFlag)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	FName DoneFlag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	TObjectPtr<AStoryEvent> EventToPlay;

	// 이 아이템이 있어야 EventToPlay, 없으면 MissingItemEvent (예: 결합한 휴대폰이 있어야 외출)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Item")
	FName RequiredItemID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Item")
	TObjectPtr<AStoryEvent> MissingItemEvent;

	// 플레이어가 상자에 들어오면 시작 (F 안내는 표시하지 않음)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	bool bPlayOnOverlap = false;

	// 조건이 되면 바로 시작
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	bool bAutoPlay = false;

	// true 면 한 번 쓰고 사라지지 않고 계속 반복 (예: 이동 제한 구역 독백)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	bool bRepeatable = false;

	// 처음 시선을 맞췄을 때 띄울 조작 안내 (예: 휴대폰 → "F키를 눌러 상호작용할 수 있다.")
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	FTutorialStep FocusTutorial;

	// 위 안내를 이미 보여줬는지 (PlayerController 가 바꾼다)
	bool bFocusTutorialShown = false;

protected:
	UFUNCTION()
	void OnBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	void StartEvent(AActor* Interactor);

	bool bUsed = false;
};
