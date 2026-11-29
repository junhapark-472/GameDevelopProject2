#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "StoryWidget.generated.h"

class AStoryEvent;
class UBorder;
class UButton;
class UTextBlock;
class UVerticalBox;

// 이야기 이벤트 화면 (08강 UMG)
// - 화면 하단 대사창 (이름 + 대사)
// - 화면 가운데 선택지 버튼 (두 번째 선택지가 비어 있으면 버튼 하나)
// - 검은 화면 (암전) + 엔딩/메인 메뉴 제목과 버튼
// 화면 구성은 C++ 에서 만든다 (WidgetTree->ConstructWidget)
UCLASS()
class GSD2_PROJECT_API UStoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(AStoryEvent* InOwnerEvent);

	void ShowLine(const FText& Speaker, const FText& Text);

	// 검은 화면 독백: 대사창 없이 화면 하단 가운데 흰 글씨 (기획서 2단계)
	void ShowNarration(const FText& Text);

	// 대사창 / 독백 글씨 지우기
	void HideLine();

	// 화면 가운데 카드 (예: 휴대폰 화면 "배터리 3%")
	void ShowCard(const FText& Text);
	void SetBlack(bool bBlack);
	void ShowChoices(const FText& ChoiceA, const FText& ChoiceB);
	void ShowEnding(const FText& Title, const FText& FirstButtonLabel);

protected:
	UFUNCTION()
	void OnChoiceAClicked();

	UFUNCTION()
	void OnChoiceBClicked();

	UFUNCTION()
	void OnEndingFirstClicked();

	UFUNCTION()
	void OnEndingQuitClicked();

private:
	UButton* MakeButton(const FText& Label, float FontSize);
	UTextBlock* MakeText(const FText& Text, float FontSize);

	UPROPERTY(Transient)
	TObjectPtr<AStoryEvent> OwnerEvent;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> BlackScreen;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> DialogueBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpeakerText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LineText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NarrationText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CardBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CardText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ChoiceBox;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> EndingBox;
};
