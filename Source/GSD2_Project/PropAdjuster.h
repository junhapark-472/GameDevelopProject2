#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PropAdjuster.generated.h"

// 리이비 님 맵은 수정하지 않고, 게임이 시작될 때 맵 물건의 위치만 살짝 옮긴다
// (예: 공중에 떠 있는 양치컵을 세면대 위로)
UCLASS()
class GSD2_PROJECT_API APropAdjuster : public AActor
{
	GENERATED_BODY()

public:
	APropAdjuster();

	// 옮길 액터 이름 → 옮길 거리 (월드 기준)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PropAdjuster")
	TMap<FName, FVector> MoveOffsets;

	// 게임에서 숨길 액터 이름 (예: 냉장고 옆 가족 그림 액자)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PropAdjuster")
	TArray<FName> HideActorNames;

	// 조준(F 상호작용)에서 무시할 액터 이름 (보이고 부딪히기는 그대로)
	// 예: 일기장 모델이 옆에 끼워진 쪽지를 가려서 쪽지를 조준할 수 없을 때
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PropAdjuster")
	TArray<FName> IgnoreTraceActorNames;

protected:
	virtual void BeginPlay() override;
};
