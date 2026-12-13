#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "PhoneWidget.generated.h"

class AStoryEvent;
class UBorder;
class UButton;
class UHorizontalBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UWidget;

// 13씬 휴대폰 화면 (08강 UMG, 위젯 블루프린트 없이 코드로 조립)
// 전원 → (배터리 없음) → 보조배터리 연결 → 충전 → 잠금 화면 → 긴급전화 → 112 입력 → 연결 중 → 통화
// 12/13: 실제 휴대폰처럼 보이도록 다시 꾸밈
//  - 둥근 몸체/화면(RoundedBox 브러시), 상단 상태 표시줄, 배터리 아이콘, 둥근 숫자 키패드
//  - "몸으로 하는 행동"(전원 누르기, 보조배터리 연결)은 휴대폰 아래 버튼,
//    "휴대폰 화면 안의 조작"(긴급전화, 숫자, 통화)은 화면 안 버튼으로 나눴다
UCLASS()
class GSD2_PROJECT_API UPhoneWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(AStoryEvent* InOwnerEvent, bool bInHasBattery);

protected:
	virtual void NativeDestruct() override;

	UFUNCTION()
	void OnPowerClicked();

	UFUNCTION()
	void OnBatteryClicked();

	UFUNCTION()
	void OnEmergencyClicked();

	UFUNCTION()
	void OnDigitClicked();

	UFUNCTION()
	void OnDeleteClicked();

	UFUNCTION()
	void OnCallClicked();

private:
	// 화면 상태
	void ShowOffScreen();
	void UpdateCharge();
	void ShowLockScreen();
	void ShowCalling();
	void FinishCall();
	void UpdateDialText();
	void SetScreenOn(bool bOn, const FLinearColor& Wallpaper);

	// 화면 안 / 휴대폰 아래 내용을 비운다 (상태가 바뀔 때마다 다시 만든다)
	void ClearScreen();

	// 꾸미기 도우미
	static FSlateBrush MakeRoundBrush(const FLinearColor& Fill, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f);
	UBorder* MakePanel(const FLinearColor& Fill, float Radius, const FMargin& InPadding);
	UButton* MakeRoundButton(const FLinearColor& Fill, float Radius);
	UTextBlock* MakeText(const FString& Text, float FontSize, const FLinearColor& Color = FLinearColor::White, FName Typeface = NAME_None);
	USizeBox* MakeSized(UWidget* Content, float Width, float Height);
	UWidget* MakeBatteryIcon(float Percent, const FLinearColor& FillColor, float Width, float Height, bool bKeepFill);
	UButton* AddActionButton(const FString& Label);
	void AddScreenText(const FString& Text, float FontSize, const FLinearColor& Color = FLinearColor::White, FName Typeface = NAME_None, float TopPadding = 0.f);
	void AddScreenSpacer(bool bFill, float Height = 0.f);

	UPROPERTY(Transient)
	TObjectPtr<AStoryEvent> OwnerEvent;

	// 화면 (배경색 = 꺼짐/배경화면)
	UPROPERTY(Transient)
	TObjectPtr<UBorder> ScreenPanel;

	// 화면 맨 위 상태 표시줄 (시간 / 배터리)
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> StatusBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusBattery;

	// 화면 맨 아래 홈 표시 막대 (화면이 켜졌을 때만)
	UPROPERTY(Transient)
	TObjectPtr<UWidget> HomeBar;

	// 화면 안 내용
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ScreenContent;

	// 휴대폰 아래: 주인공 생각 한 줄 + 행동 버튼
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Caption;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> ActionArea;

	// 충전 중 배터리 아이콘의 채워지는 부분
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> BatteryFill;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ChargeText;

	// 긴급전화 화면의 번호 / 안내
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DialText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DialError;

	// 숫자 버튼 (0~9)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> DigitButtons;

	FString DialNumber;
	bool bHasBattery = false;
	float ChargePercent = 0.f;
	FTimerHandle ChargeTimer;
	FTimerHandle CallTimer;
};
