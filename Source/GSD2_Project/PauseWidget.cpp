#include "PauseWidget.h"
#include "GSD2_ProjectPlayerController.h"
#include "GSD2FunctionLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

void UPauseWidget::Setup(AGSD2_ProjectPlayerController* InOwnerPC)
{
	OwnerPC = InOwnerPC;
	if (!WidgetTree) return;

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Canvas;

	// 화면 전체를 어둡게
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.7f));
	if (UCanvasPanelSlot* DimSlot = Canvas->AddChildToCanvas(Dim))
	{
		DimSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		DimSlot->SetOffsets(FMargin(0.f));
	}

	// 가운데 메뉴
	Panel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
	}

	if (UVerticalBoxSlot* TitleSlot = Panel->AddChildToVerticalBox(MakeText(TEXT("일시정지"), 36.f)))
	{
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 24.f));
	}

	AddButton(TEXT("계속하기"))->OnClicked.AddDynamic(this, &UPauseWidget::OnResumeClicked);

	// 설정 (레벨이 바뀌어도 값이 유지되도록 PlayerController 의 static 값 사용)
	if (UVerticalBoxSlot* SettingSlot = Panel->AddChildToVerticalBox(MakeText(TEXT("설정"), 22.f)))
	{
		SettingSlot->SetPadding(FMargin(0.f, 20.f, 0.f, 6.f));
	}
	UTextBlock* ValueText = nullptr;
	AddSlider(TEXT("전체 볼륨"), 0.f, 1.f, AGSD2_ProjectPlayerController::MasterVolume, ValueText)
		->OnValueChanged.AddDynamic(this, &UPauseWidget::OnVolumeChanged);
	VolumeText = ValueText;
	AddSlider(TEXT("마우스 감도"), 0.2f, 2.f, AGSD2_ProjectPlayerController::MouseSensitivity, ValueText)
		->OnValueChanged.AddDynamic(this, &UPauseWidget::OnSensitivityChanged);
	SensitivityText = ValueText;
	OnVolumeChanged(AGSD2_ProjectPlayerController::MasterVolume);
	OnSensitivityChanged(AGSD2_ProjectPlayerController::MouseSensitivity);

	if (UVerticalBoxSlot* GapSlot = Panel->AddChildToVerticalBox(MakeText(TEXT(""), 10.f)))
	{
		GapSlot->SetPadding(FMargin(0.f, 10.f));
	}
	AddButton(TEXT("메인 메뉴로"))->OnClicked.AddDynamic(this, &UPauseWidget::OnMainMenuClicked);
	AddButton(TEXT("게임 종료"))->OnClicked.AddDynamic(this, &UPauseWidget::OnQuitClicked);
}

UTextBlock* UPauseWidget::MakeText(const FString& Text, float FontSize)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = FontSize;
	Block->SetFont(Font);
	Block->SetJustification(ETextJustify::Center);
	return Block;
}

UButton* UPauseWidget::AddButton(const FString& Label)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(FLinearColor(0.08f, 0.08f, 0.08f, 0.9f)); // 어두운 버튼 + 흰 글씨
	Button->AddChild(MakeText(Label, 20.f));
	if (UVerticalBoxSlot* ButtonSlot = Panel->AddChildToVerticalBox(Button))
	{
		ButtonSlot->SetPadding(FMargin(0.f, 5.f));
	}
	return Button;
}

USlider* UPauseWidget::AddSlider(const FString& Label, float MinValue, float MaxValue, float Value, UTextBlock*& OutValueText)
{
	// "이름  [=====o----]  값" 한 줄
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	UTextBlock* LabelText = MakeText(Label, 18.f);
	LabelText->SetMinDesiredWidth(120.f);
	Row->AddChildToHorizontalBox(LabelText);

	USlider* Slider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
	Slider->SetMinValue(MinValue);
	Slider->SetMaxValue(MaxValue);
	Slider->SetValue(Value);
	// 슬라이더 가로 길이 고정
	USizeBox* SliderBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	SliderBox->SetWidthOverride(260.f);
	SliderBox->SetContent(Slider);
	if (UHorizontalBoxSlot* SliderSlot = Row->AddChildToHorizontalBox(SliderBox))
	{
		SliderSlot->SetVerticalAlignment(VAlign_Center);
		SliderSlot->SetPadding(FMargin(10.f, 0.f));
	}

	OutValueText = MakeText(TEXT(""), 18.f);
	OutValueText->SetMinDesiredWidth(60.f);
	Row->AddChildToHorizontalBox(OutValueText);

	if (UVerticalBoxSlot* RowSlot = Panel->AddChildToVerticalBox(Row))
	{
		RowSlot->SetPadding(FMargin(0.f, 6.f));
	}
	return Slider;
}

void UPauseWidget::OnResumeClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));
	if (OwnerPC)
	{
		OwnerPC->TogglePause();
	}
}

void UPauseWidget::OnMainMenuClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));
	if (OwnerPC)
	{
		OwnerPC->SetPause(false);
	}
	UGameplayStatics::OpenLevel(this, TEXT("L_Menu_Yonggyu"));
}

void UPauseWidget::OnQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, OwnerPC, EQuitPreference::Quit, false);
}

void UPauseWidget::OnVolumeChanged(float Value)
{
	if (OwnerPC)
	{
		OwnerPC->SetMasterVolume(Value);
	}
	VolumeText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Value * 100.f))));
}

void UPauseWidget::OnSensitivityChanged(float Value)
{
	AGSD2_ProjectPlayerController::MouseSensitivity = Value;
	SensitivityText->SetText(FText::FromString(FString::Printf(TEXT("%.1f"), Value)));
}
