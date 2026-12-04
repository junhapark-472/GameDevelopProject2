#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PauseWidget.generated.h"

class AGSD2_ProjectPlayerController;
class USlider;
class UTextBlock;
class UVerticalBox;

// ESC 일시정지 화면 (08강 UMG, 화면 구성은 C++ 에서 만든다)
// - 계속하기 / 메인 메뉴로 / 게임 종료
// - 설정: 전체 볼륨, 마우스 감도 (슬라이더)
UCLASS()
class GSD2_PROJECT_API UPauseWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(AGSD2_ProjectPlayerController* InOwnerPC);

protected:
	UFUNCTION()
	void OnResumeClicked();

	UFUNCTION()
	void OnMainMenuClicked();

	UFUNCTION()
	void OnQuitClicked();

	UFUNCTION()
	void OnVolumeChanged(float Value);

	UFUNCTION()
	void OnSensitivityChanged(float Value);

private:
	UTextBlock* MakeText(const FString& Text, float FontSize);
	class UButton* AddButton(const FString& Label);
	USlider* AddSlider(const FString& Label, float MinValue, float MaxValue, float Value, UTextBlock*& OutValueText);

	UPROPERTY(Transient)
	TObjectPtr<AGSD2_ProjectPlayerController> OwnerPC;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Panel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> VolumeText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SensitivityText;
};
