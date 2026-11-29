#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ReservationWidget.generated.h"

class AStoryEvent;
class UTextBlock;
class UVerticalBox;

// 3단계 방탈출 카페 예약 화면 (08강 UMG, 화면 구성은 C++ 에서 만든다)
// - 카페 이름, 위치, 테마, 날짜, 시간, 예약자 이름, 전화번호가 미리 채워져 있다
// - 플레이어가 누를 수 있는 것은 [예약하기] 버튼 하나 (기획서 3.5)
// - 누르면 예약 완료 안내로 바뀌고, 이벤트에 알려서 다음 독백을 재생한다
UCLASS()
class GSD2_PROJECT_API UReservationWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(AStoryEvent* InOwnerEvent);

protected:
	UFUNCTION()
	void OnReserveClicked();

private:
	void AddRow(const FString& Label, const FString& Value);
	UTextBlock* MakeText(const FString& Text, float FontSize, const FLinearColor& Color);

	UPROPERTY(Transient)
	TObjectPtr<AStoryEvent> OwnerEvent;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Page;
};
