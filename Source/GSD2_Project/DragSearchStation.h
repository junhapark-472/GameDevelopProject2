#pragma once

#include "CoreMinimal.h"
#include "InspectStation.h"
#include "GuideWidget.h"
#include "DragSearchStation.generated.h"

class ADoorBase;
class AStoryEvent;
class UBoxComponent;

// 물건 치우기 조사 화면 (최종 기획서 "3D 오브젝트 조사 시스템")
// - 고정 카메라로 서랍 안을 내려다보고, 마우스로 물건을 클릭한 채 끌어서 옆으로 치운다
// - 물건은 DragArea 상자 안에서만 움직인다 (물리 대신 위치만 바꿈)
// - 숨겨진 목표 물건(TargetActorNames)을 클릭하면 FoundEvent 재생 (아이템 획득 + 독백)
// - ESC / 마우스 오른쪽으로 언제든 나갈 수 있고, 다시 F 로 들어오면 치운 상태가 그대로 남아 있다
UCLASS()
class GSD2_PROJECT_API ADragSearchStation : public AInspectStation
{
	GENERATED_BODY()

public:
	ADragSearchStation();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	virtual bool CanInspect() const override;
	virtual void OnInspectStart() override;
	virtual void OnInspectEnd() override;
	virtual void HandleInspectPress() override;
	virtual void HandleInspectRelease() override;

	// 물건을 움직일 수 있는 범위 (위에서 본 가로/세로만 사용)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DragSearch")
	TObjectPtr<UBoxComponent> DragArea;

	// 이 서랍(문)에 붙어서 같이 움직인다 (서랍을 열면 카메라와 범위도 같이 나옴)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	TObjectPtr<ADoorBase> FollowDoor;

	// 끌어서 치울 수 있는 맵 액터 이름 (서랍 속 잡동사니)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	TArray<FName> DraggableActorNames;

	// 찾아야 하는 물건 이름 (클릭하면 획득)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	TArray<FName> TargetActorNames;

	// 게임이 시작되면 이 물건들을 이만큼 옮겨 둔다 (목표 물건을 잡동사니 아래에 숨기기)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	TMap<FName, FVector> StartMoves;

	// 한 덩어리로 같이 움직일 물건: 앞 이름(자식)을 뒤 이름(부모)에 붙인다
	// (예: 지퍼백 안의 휴대폰·이름표 → 지퍼백)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	TMap<FName, FName> AttachToActorNames;

	// 물건을 끌 때 나는 소리 (/Game/Yonggyu/Sound 의 이름)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	FName DragSoundName = TEXT("S_Rummage");

	// 0 보다 크면: 잡을 때 이만큼 들어 올리고, 놓으면 아래 물건 위에 내려놓는다 (지퍼백 쌓기)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	float LiftHeight = 0.f;

	// 목표 물건을 클릭했을 때 재생할 이벤트 (아이템 지급, 독백)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	TObjectPtr<AStoryEvent> FoundEvent;

	// 이 진행 표시가 있어야 조사 가능 (예: 서랍을 연 뒤)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	FName RequiredFlag;

	// 이 진행 표시가 생기면 더 이상 조사하지 않음 (예: 보조배터리 획득)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	FName DoneFlag;

	// 처음 조사할 때 띄울 조작 안내
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DragSearch")
	FTutorialStep DragTutorial;

private:
	// 이름으로 맵 액터 찾기 (DoorBase 와 같은 방식)
	void FindActors();

	// 마우스 커서 아래 물건 (05강 라인 트레이스)
	bool TraceUnderCursor(FHitResult& OutHit) const;

	// 놓은 물건을 바로 아래 물건(또는 바닥) 위에 내려놓기
	void DropGrabbed();

	// 맞은 물건이 덩어리의 일부(휴대폰, 이름표)면 끌 수 있는 부모(지퍼백)를 찾는다
	AActor* FindListedActor(AActor* HitActor) const;

	// 마우스 커서가 가리키는 곳이 높이 PlaneZ 인 평면과 만나는 점
	bool GetCursorPointOnPlane(float PlaneZ, FVector& OutPoint) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> Draggables;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> Targets;

	// 지금 끌고 있는 물건
	UPROPERTY(Transient)
	TObjectPtr<AActor> Grabbed;

	// 잡은 높이 / 커서와 물건 중심의 차이 / 물건 기준점과 중심의 차이
	float GrabPlaneZ = 0.f;
	FVector GrabOffset = FVector::ZeroVector;

	// 물건을 끄는 동안 나는 소리 (반복)
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> DragAudio;
	FVector PivotToCenter = FVector::ZeroVector;
	bool bTutorialShown = false;
	bool bFound = false;
};
