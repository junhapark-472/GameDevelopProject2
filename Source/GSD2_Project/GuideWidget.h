#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InputCoreTypes.h"
#include "GuideWidget.generated.h"

class UBorder;
class UTextBlock;

// 조작 안내 한 줄 (기획서: "WASD 키를 눌러 이동할 수 있다." 처럼 화면에 간단한 텍스트로 표시)
USTRUCT(BlueprintType)
struct FTutorialStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide")
	FText Text;

	// 이 키 중 하나를 누르면 "조작을 익힌 것"으로 보고 안내를 지운다 (Mouse2D = 마우스 움직임)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide")
	TArray<FKey> HideKeys;

	// 0 보다 크면 키를 누르지 않아도 이 시간(초)이 지나면 지운다
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide")
	float Duration = 0.f;
};

// 화면 안내 (08강 UMG, 화면 구성은 C++ 에서 만든다)
// - 화면 전체 검은 판: 서서히 어두워지기/밝아지기 (이벤트가 바뀌어도 이어지도록 PlayerController 가 가지고 있음)
// - 조작 안내(튜토리얼): 화면 위 가운데
// - 아이템 획득 알림: 그 아래 작게
UCLASS()
class GSD2_PROJECT_API UGuideWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup();

	// 검은 판의 진하기 (0 = 안 보임, 1 = 완전히 검음)
	void SetFadeAlpha(float Alpha);

	void ShowTutorial(const FText& Text);
	void HideTutorial();

	void ShowNotice(const FText& Text);
	void HideNotice();

private:
	UBorder* MakeBox(class UCanvasPanel* Canvas, float AnchorY, TObjectPtr<UTextBlock>& OutText, float FontSize);

	UPROPERTY(Transient)
	TObjectPtr<UBorder> FadeBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TutorialBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TutorialText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> NoticeBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NoticeText;
};
