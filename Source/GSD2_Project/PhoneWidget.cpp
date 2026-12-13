#include "PhoneWidget.h"
#include "GSD2FunctionLibrary.h"
#include "StoryEvent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/SlateTypes.h"
#include "TimerManager.h"

namespace PhoneStyle
{
	// 색은 한곳에 모아 두고 이름으로 쓴다
	// FLinearColor 는 "선형" 색이라 그대로 쓰면 화면에서 허옇게 뜬다
	// → 포토샵/피그마에서 쓰는 sRGB 16진수 색(FColor)으로 적고 FLinearColor 로 바꿔서 쓴다
	const FLinearColor Body(FColor::FromHex(TEXT("0E0E10")));          // 몸체
	const FLinearColor Bezel(FColor::FromHex(TEXT("3A3A40")));         // 몸체 테두리
	const FLinearColor LockWallpaper(FColor::FromHex(TEXT("0D1B3A")));  // 잠금 화면 배경 (짙은 남색)
	const FLinearColor DialWallpaper(FColor::FromHex(TEXT("0B0B0D")));  // 전화 화면 배경
	const FLinearColor Key(FColor::FromHex(TEXT("333336")));           // 숫자 버튼
	const FLinearColor Green(FColor::FromHex(TEXT("30C35A")));         // 통화
	const FLinearColor Red(FColor::FromHex(TEXT("FF5A4E")));           // 경고
	const FLinearColor Grey(FColor::FromHex(TEXT("9A9AA0")));          // 보조 글씨

	const float PhoneWidth = 360.f;
	const float PhoneHeight = 720.f;
	const float KeySize = 70.f;
	const float ChargeTime = 1.5f;
}

void UPhoneWidget::Setup(AStoryEvent* InOwnerEvent, bool bInHasBattery)
{
	OwnerEvent = InOwnerEvent;
	bHasBattery = bInHasBattery;
	if (!WidgetTree) return;

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Canvas;

	// 1) 뒤 배경을 어둡게 해서 휴대폰에 집중되도록
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.6f));
	if (UCanvasPanelSlot* DimSlot = Canvas->AddChildToCanvas(Dim))
	{
		DimSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		DimSlot->SetOffsets(FMargin(0.f));
	}

	// 2) 휴대폰 + 아래 생각/버튼을 세로로 묶어서 화면 가운데에
	UVerticalBox* Group = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UCanvasPanelSlot* GroupSlot = Canvas->AddChildToCanvas(Group))
	{
		GroupSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		GroupSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		GroupSlot->SetAutoSize(true);
	}

	// 3) 몸체: 둥근 검은 판 + 얇은 테두리, 안쪽 여백이 베젤
	UBorder* Body = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Body->SetBrush(MakeRoundBrush(PhoneStyle::Body, 48.f, PhoneStyle::Bezel, 2.f));
	Body->SetPadding(FMargin(11.f));
	if (UVerticalBoxSlot* BodySlot = Group->AddChildToVerticalBox(MakeSized(Body, PhoneStyle::PhoneWidth, PhoneStyle::PhoneHeight)))
	{
		BodySlot->SetHorizontalAlignment(HAlign_Center);
	}

	// 4) 화면: 둥근 판 (색을 바꿔서 꺼짐 / 배경화면 표현)
	ScreenPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	ScreenPanel->SetPadding(FMargin(0.f));
	Body->SetContent(ScreenPanel);

	UVerticalBox* ScreenColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ScreenPanel->SetContent(ScreenColumn);

	// 4-1) 화면 위쪽: 카메라 구멍(가운데 알약 모양) + 상태 표시줄(시간, 배터리)
	UOverlay* Top = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	ScreenColumn->AddChildToVerticalBox(Top);

	StatusBar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UOverlaySlot* BarSlot = Top->AddChildToOverlay(StatusBar))
	{
		BarSlot->SetPadding(FMargin(28.f, 14.f, 26.f, 0.f));
		BarSlot->SetHorizontalAlignment(HAlign_Fill);
	}
	StatusBar->AddChildToHorizontalBox(MakeText(TEXT("3:24"), 15.f, FLinearColor::White, TEXT("Bold")));
	if (UHorizontalBoxSlot* GapSlot = StatusBar->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass())))
	{
		GapSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	StatusBattery = MakeText(TEXT("5%"), 13.f, PhoneStyle::Red, TEXT("Bold"));
	if (UHorizontalBoxSlot* PercentSlot = StatusBar->AddChildToHorizontalBox(StatusBattery))
	{
		PercentSlot->SetVerticalAlignment(VAlign_Center);
		PercentSlot->SetPadding(FMargin(0.f, 0.f, 5.f, 0.f));
	}
	if (UHorizontalBoxSlot* IconSlot = StatusBar->AddChildToHorizontalBox(MakeBatteryIcon(0.08f, PhoneStyle::Red, 24.f, 12.f, false)))
	{
		IconSlot->SetVerticalAlignment(VAlign_Center);
	}

	UBorder* Island = MakePanel(FLinearColor::Black, 13.f, FMargin(0.f));
	if (UOverlaySlot* IslandSlot = Top->AddChildToOverlay(MakeSized(Island, 96.f, 26.f)))
	{
		IslandSlot->SetHorizontalAlignment(HAlign_Center);
		IslandSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	}

	// 4-2) 화면 내용 (상태마다 다시 만든다)
	ScreenContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UVerticalBoxSlot* ContentSlot = ScreenColumn->AddChildToVerticalBox(ScreenContent))
	{
		ContentSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ContentSlot->SetPadding(FMargin(22.f, 12.f, 22.f, 0.f));
	}

	// 4-3) 화면 아래 홈 표시 막대
	HomeBar = MakeSized(MakePanel(FLinearColor(1.f, 1.f, 1.f, 0.55f), 3.f, FMargin(0.f)), 120.f, 5.f);
	if (UVerticalBoxSlot* HomeSlot = ScreenColumn->AddChildToVerticalBox(HomeBar))
	{
		HomeSlot->SetHorizontalAlignment(HAlign_Center);
		HomeSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 10.f));
	}

	// 5) 휴대폰 아래: 주인공 생각 한 줄 + 몸으로 하는 행동 버튼
	Caption = MakeText(TEXT(""), 20.f);
	Caption->SetShadowOffset(FVector2D(1.f, 1.f));
	Caption->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	if (UVerticalBoxSlot* CaptionSlot = Group->AddChildToVerticalBox(Caption))
	{
		CaptionSlot->SetHorizontalAlignment(HAlign_Center);
		CaptionSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));
	}

	ActionArea = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* ActionSlot = Group->AddChildToVerticalBox(ActionArea))
	{
		ActionSlot->SetHorizontalAlignment(HAlign_Center);
		ActionSlot->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	}

	// 처음: 꺼져 있는 휴대폰
	ShowOffScreen();
}

void UPhoneWidget::NativeDestruct()
{
	// 위젯이 사라진 뒤에 타이머가 불리지 않도록
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ChargeTimer);
		World->GetTimerManager().ClearTimer(CallTimer);
	}
	Super::NativeDestruct();
}

// ---------------- 화면 상태 ----------------

void UPhoneWidget::ShowOffScreen()
{
	ClearScreen();
	SetScreenOn(false, FLinearColor::Black);
	AddActionButton(TEXT("전원 버튼 누르기"))->OnClicked.AddDynamic(this, &UPhoneWidget::OnPowerClicked);
}

void UPhoneWidget::OnPowerClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));
	ClearScreen();

	// 화면은 켜지지 않고, 빈 배터리 그림만 잠깐 뜨는 느낌
	SetScreenOn(false, FLinearColor::Black);
	AddScreenSpacer(true);
	if (UVerticalBoxSlot* IconSlot = ScreenContent->AddChildToVerticalBox(MakeBatteryIcon(0.06f, PhoneStyle::Red, 120.f, 56.f, false)))
	{
		IconSlot->SetHorizontalAlignment(HAlign_Center);
	}
	AddScreenSpacer(true);

	if (bHasBattery)
	{
		Caption->SetText(FText::FromString(TEXT("배터리가 없잖아...")));
		AddActionButton(TEXT("보조배터리 연결"))->OnClicked.AddDynamic(this, &UPhoneWidget::OnBatteryClicked);
	}
	else
	{
		Caption->SetText(FText::FromString(TEXT("배터리가 없잖아... 보조배터리가 있어야 할 것 같다.")));
	}
}

void UPhoneWidget::OnBatteryClicked()
{
	// 보조배터리 연결 소리 (인벤토리 결합과 같은 소리)
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_Combine"));
	ClearScreen();
	SetScreenOn(false, FLinearColor::Black);

	// 배터리 아이콘이 조금씩 차오르는 충전 화면
	AddScreenSpacer(true);
	if (UVerticalBoxSlot* IconSlot = ScreenContent->AddChildToVerticalBox(MakeBatteryIcon(0.f, PhoneStyle::Green, 120.f, 56.f, true)))
	{
		IconSlot->SetHorizontalAlignment(HAlign_Center);
	}
	ChargeText = MakeText(TEXT("충전 중 0%"), 17.f, PhoneStyle::Grey);
	if (UVerticalBoxSlot* TextSlot = ScreenContent->AddChildToVerticalBox(ChargeText))
	{
		TextSlot->SetHorizontalAlignment(HAlign_Center);
		TextSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
	}
	AddScreenSpacer(true);

	// 06강 타이머: 0.05초마다 조금씩 채우고, 다 차면 잠금 화면
	ChargePercent = 0.f;
	GetWorld()->GetTimerManager().SetTimer(ChargeTimer, this, &UPhoneWidget::UpdateCharge, 0.05f, true);
}

void UPhoneWidget::UpdateCharge()
{
	ChargePercent = FMath::Min(ChargePercent + 0.05f / PhoneStyle::ChargeTime, 1.f);

	// 실제로는 몇 % 만 찬 상태 (아이콘은 0 → 25%, 숫자는 0 → 5%)
	if (BatteryFill)
	{
		BatteryFill->SetWidthOverride((120.f - 10.f) * 0.25f * ChargePercent);
	}
	if (ChargeText)
	{
		ChargeText->SetText(FText::FromString(FString::Printf(TEXT("충전 중 %d%%"), FMath::RoundToInt(ChargePercent * 5.f))));
	}

	if (ChargePercent >= 1.f)
	{
		GetWorld()->GetTimerManager().ClearTimer(ChargeTimer);
		ShowLockScreen();
	}
}

void UPhoneWidget::ShowLockScreen()
{
	ClearScreen();
	SetScreenOn(true, PhoneStyle::LockWallpaper);

	// 잠금 화면: 큰 시계 + 안내 + 아래쪽 긴급전화 버튼
	AddScreenText(TEXT("잠김"), 14.f, PhoneStyle::Grey, NAME_None, 34.f);
	AddScreenText(TEXT("03:24"), 78.f, FLinearColor::White, TEXT("Light"), 0.f);
	AddScreenText(TEXT("잠금을 풀 수 없습니다\n긴급전화만 걸 수 있습니다"), 14.f, PhoneStyle::Grey, NAME_None, 6.f);
	AddScreenSpacer(true);

	UButton* Emergency = MakeRoundButton(FLinearColor(1.f, 1.f, 1.f, 0.14f), 22.f);
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Emergency->AddChild(MakeText(TEXT("긴급전화"), 17.f, FLinearColor::White, TEXT("Bold")))))
	{
		LabelSlot->SetPadding(FMargin(30.f, 10.f));
	}
	Emergency->OnClicked.AddDynamic(this, &UPhoneWidget::OnEmergencyClicked);
	if (UVerticalBoxSlot* ButtonSlot = ScreenContent->AddChildToVerticalBox(Emergency))
	{
		ButtonSlot->SetHorizontalAlignment(HAlign_Center);
		ButtonSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
	}

	Caption->SetText(FText::FromString(TEXT("됐다...!")));
}

void UPhoneWidget::OnEmergencyClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_PhoneKey"));
	ClearScreen();
	SetScreenOn(true, PhoneStyle::DialWallpaper);
	DialNumber.Empty();

	// 위: 제목 + 누른 번호 + 안내(틀렸을 때)
	AddScreenText(TEXT("긴급전화"), 15.f, PhoneStyle::Red, TEXT("Bold"), 10.f);
	DialText = MakeText(TEXT(" "), 40.f, FLinearColor::White, TEXT("Light"));
	if (UVerticalBoxSlot* NumberSlot = ScreenContent->AddChildToVerticalBox(DialText))
	{
		NumberSlot->SetHorizontalAlignment(HAlign_Center);
		NumberSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}
	DialError = MakeText(TEXT(" "), 14.f, PhoneStyle::Red);
	if (UVerticalBoxSlot* ErrorSlot = ScreenContent->AddChildToVerticalBox(DialError))
	{
		ErrorSlot->SetHorizontalAlignment(HAlign_Center);
	}
	AddScreenSpacer(true);

	// 숫자 키패드: 1 2 3 / 4 5 6 / 7 8 9 / (빈칸) 0 지우기 — 둥근 버튼 + 작은 영문자 (실제 휴대폰처럼)
	static const TCHAR* Letters[10] = { TEXT("+"), TEXT(" "), TEXT("ABC"), TEXT("DEF"), TEXT("GHI"), TEXT("JKL"), TEXT("MNO"), TEXT("PQRS"), TEXT("TUV"), TEXT("WXYZ") };
	const int32 Layout[4][3] = { {1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {-1, 0, -2} };
	DigitButtons.SetNum(10);

	for (int32 Row = 0; Row < 4; ++Row)
	{
		UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UVerticalBoxSlot* RowSlot = ScreenContent->AddChildToVerticalBox(RowBox))
		{
			RowSlot->SetPadding(FMargin(0.f, 5.f));
		}

		for (int32 Col = 0; Col < 3; ++Col)
		{
			const int32 Key = Layout[Row][Col];
			UWidget* Cell = nullptr;

			if (Key >= 0)
			{
				// 숫자 버튼: 원 모양 (반지름 = 크기의 절반)
				UButton* Button = MakeRoundButton(PhoneStyle::Key, PhoneStyle::KeySize * 0.5f);
				UVerticalBox* Face = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
				if (UVerticalBoxSlot* DigitSlot = Face->AddChildToVerticalBox(MakeText(FString::FromInt(Key), 28.f)))
				{
					DigitSlot->SetHorizontalAlignment(HAlign_Center);
				}
				if (UVerticalBoxSlot* LetterSlot = Face->AddChildToVerticalBox(MakeText(Letters[Key], 9.f, PhoneStyle::Grey, TEXT("Bold"))))
				{
					LetterSlot->SetHorizontalAlignment(HAlign_Center);
				}
				if (UButtonSlot* FaceSlot = Cast<UButtonSlot>(Button->AddChild(Face)))
				{
					FaceSlot->SetHorizontalAlignment(HAlign_Center);
					FaceSlot->SetVerticalAlignment(VAlign_Center);
				}
				Button->OnClicked.AddDynamic(this, &UPhoneWidget::OnDigitClicked);
				DigitButtons[Key] = Button;
				Cell = MakeSized(Button, PhoneStyle::KeySize, PhoneStyle::KeySize);
			}
			else if (Key == -2)
			{
				// 지우기: 배경 없는 글씨 버튼
				UButton* Button = MakeRoundButton(FLinearColor::Transparent, PhoneStyle::KeySize * 0.5f);
				if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Button->AddChild(MakeText(TEXT("지우기"), 15.f, PhoneStyle::Grey))))
				{
					LabelSlot->SetHorizontalAlignment(HAlign_Center);
					LabelSlot->SetVerticalAlignment(VAlign_Center);
				}
				Button->OnClicked.AddDynamic(this, &UPhoneWidget::OnDeleteClicked);
				Cell = MakeSized(Button, PhoneStyle::KeySize, PhoneStyle::KeySize);
			}
			else
			{
				Cell = MakeSized(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass()), PhoneStyle::KeySize, PhoneStyle::KeySize);
			}

			if (UHorizontalBoxSlot* CellSlot = RowBox->AddChildToHorizontalBox(Cell))
			{
				CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				CellSlot->SetHorizontalAlignment(HAlign_Center);
			}
		}
	}

	// 맨 아래 가운데: 초록색 통화 버튼
	UButton* Call = MakeRoundButton(PhoneStyle::Green, PhoneStyle::KeySize * 0.5f);
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Call->AddChild(MakeText(TEXT("통화"), 17.f, FLinearColor::White, TEXT("Bold")))))
	{
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	Call->OnClicked.AddDynamic(this, &UPhoneWidget::OnCallClicked);
	if (UVerticalBoxSlot* CallSlot = ScreenContent->AddChildToVerticalBox(MakeSized(Call, PhoneStyle::KeySize, PhoneStyle::KeySize)))
	{
		CallSlot->SetHorizontalAlignment(HAlign_Center);
		CallSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 14.f));
	}
}

void UPhoneWidget::OnDigitClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_PhoneKey"));
	// 어느 숫자인지: 마우스가 올라가 있는 버튼을 찾는다 (OnClicked 는 어떤 버튼인지 알려 주지 않으므로)
	for (int32 Digit = 0; Digit < DigitButtons.Num(); ++Digit)
	{
		if (DigitButtons[Digit] && DigitButtons[Digit]->IsHovered() && DialNumber.Len() < 12)
		{
			DialNumber.AppendInt(Digit);
		}
	}
	UpdateDialText();
}

void UPhoneWidget::OnDeleteClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_PhoneKey"));
	if (!DialNumber.IsEmpty())
	{
		DialNumber.LeftChopInline(1);
	}
	UpdateDialText();
}

void UPhoneWidget::OnCallClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_PhoneKey"));
	if (DialNumber != TEXT("112"))
	{
		DialNumber.Empty();
		UpdateDialText();
		DialError->SetText(FText::FromString(TEXT("연결할 수 없는 번호입니다.")));
		return;
	}

	ShowCalling();
}

void UPhoneWidget::ShowCalling()
{
	ClearScreen();
	SetScreenOn(true, PhoneStyle::DialWallpaper);

	AddScreenText(TEXT("긴급전화"), 16.f, PhoneStyle::Grey, NAME_None, 70.f);
	AddScreenText(TEXT("112"), 54.f, FLinearColor::White, TEXT("Bold"), 6.f);
	AddScreenText(TEXT("연결 중..."), 18.f, PhoneStyle::Grey, NAME_None, 10.f);
	AddScreenSpacer(true);

	// 잠깐 "연결 중" 화면을 보여 준 뒤 통화 장면으로
	GetWorld()->GetTimerManager().SetTimer(CallTimer, this, &UPhoneWidget::FinishCall, 1.2f, false);
}

void UPhoneWidget::FinishCall()
{
	if (OwnerEvent)
	{
		OwnerEvent->OnPhoneCalled();
	}
}

void UPhoneWidget::UpdateDialText()
{
	// 빈 문자열이면 줄 높이가 0 이 되어 화면이 들썩이므로 공백 한 칸
	DialText->SetText(FText::FromString(DialNumber.IsEmpty() ? TEXT(" ") : DialNumber));
	DialError->SetText(FText::FromString(TEXT(" ")));
}

void UPhoneWidget::SetScreenOn(bool bOn, const FLinearColor& Wallpaper)
{
	ScreenPanel->SetBrush(MakeRoundBrush(Wallpaper, 38.f));
	const ESlateVisibility Vis = bOn ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden;
	StatusBar->SetVisibility(Vis);
	HomeBar->SetVisibility(Vis);
}

void UPhoneWidget::ClearScreen()
{
	ScreenContent->ClearChildren();
	ActionArea->ClearChildren();
	Caption->SetText(FText::GetEmpty());
	DigitButtons.Reset();
	BatteryFill = nullptr;
	ChargeText = nullptr;
}

// ---------------- 꾸미기 도우미 ----------------

FSlateBrush UPhoneWidget::MakeRoundBrush(const FLinearColor& Fill, float Radius, const FLinearColor& Outline, float OutlineWidth)
{
	// RoundedBox: 이미지 없이 모서리가 둥근 사각형을 그리는 브러시 (반지름이 크기의 절반이면 원)
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(Fill);
	Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	Brush.OutlineSettings.Color = FSlateColor(Outline);
	Brush.OutlineSettings.Width = OutlineWidth;
	return Brush;
}

UBorder* UPhoneWidget::MakePanel(const FLinearColor& Fill, float Radius, const FMargin& InPadding)
{
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrush(MakeRoundBrush(Fill, Radius));
	Panel->SetPadding(InPadding);
	return Panel;
}

UButton* UPhoneWidget::MakeRoundButton(const FLinearColor& Fill, float Radius)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());

	// 평소 / 마우스 올림 / 누름 세 가지 모양 (조금씩 밝게)
	const FLinearColor Hover = Fill.A > 0.f ? Fill + FLinearColor(0.04f, 0.04f, 0.04f, 0.f) : FLinearColor(1.f, 1.f, 1.f, 0.08f);
	const FLinearColor Press = Fill.A > 0.f ? Fill + FLinearColor(0.10f, 0.10f, 0.10f, 0.f) : FLinearColor(1.f, 1.f, 1.f, 0.16f);
	FButtonStyle Style = Button->GetStyle();
	Style.Normal = MakeRoundBrush(Fill, Radius);
	Style.Hovered = MakeRoundBrush(Hover, Radius);
	Style.Pressed = MakeRoundBrush(Press, Radius);
	Style.NormalPadding = FMargin(0.f);
	Style.PressedPadding = FMargin(0.f);
	Button->SetStyle(Style);
	return Button;
}

UTextBlock* UPhoneWidget::MakeText(const FString& Text, float FontSize, const FLinearColor& Color, FName Typeface)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	Block->SetColorAndOpacity(FSlateColor(Color));

	FSlateFontInfo Font = Block->GetFont();
	Font.Size = FontSize;
	if (!Typeface.IsNone())
	{
		Font.TypefaceFontName = Typeface; // 기본 글꼴(Roboto)의 Bold / Light (한글은 기본 대체 글꼴)
	}
	Block->SetFont(Font);
	Block->SetJustification(ETextJustify::Center);
	return Block;
}

USizeBox* UPhoneWidget::MakeSized(UWidget* Content, float Width, float Height)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(Width);
	Box->SetHeightOverride(Height);
	Box->AddChild(Content);
	return Box;
}

UWidget* UPhoneWidget::MakeBatteryIcon(float Percent, const FLinearColor& FillColor, float Width, float Height, bool bKeepFill)
{
	// 배터리 그림 = 테두리만 있는 둥근 사각형 + 안쪽 채움 막대 + 오른쪽 작은 꼭지
	const float Line = FMath::Max(1.5f, Height * 0.06f);
	const float Gap = FMath::Max(1.5f, Height * 0.06f);

	UHorizontalBox* Icon = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrush(MakeRoundBrush(FLinearColor::Transparent, Height * 0.22f, FLinearColor(0.85f, 0.85f, 0.88f, 1.f), Line));
	Frame->SetPadding(FMargin(Line + Gap));
	Frame->SetHorizontalAlignment(HAlign_Left);
	Frame->SetVerticalAlignment(VAlign_Fill);

	const float Inner = Width - 2.f * (Line + Gap);
	USizeBox* Fill = MakeSized(MakePanel(FillColor, Height * 0.12f, FMargin(0.f)), FMath::Max(Inner * Percent, 0.f), Height - 2.f * (Line + Gap));
	Frame->SetContent(Fill);
	if (bKeepFill)
	{
		BatteryFill = Fill;
	}
	Icon->AddChildToHorizontalBox(MakeSized(Frame, Width, Height));

	UBorder* Nub = MakePanel(FLinearColor(0.85f, 0.85f, 0.88f, 1.f), Height * 0.1f, FMargin(0.f));
	if (UHorizontalBoxSlot* NubSlot = Icon->AddChildToHorizontalBox(MakeSized(Nub, FMath::Max(2.f, Height * 0.12f), Height * 0.4f)))
	{
		NubSlot->SetVerticalAlignment(VAlign_Center);
		NubSlot->SetPadding(FMargin(Gap * 0.5f, 0.f, 0.f, 0.f));
	}
	return Icon;
}

UButton* UPhoneWidget::AddActionButton(const FString& Label)
{
	// 휴대폰 밖의 행동 버튼: 반투명 알약 모양 + 흰 테두리
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style = Button->GetStyle();
	Style.Normal = MakeRoundBrush(FLinearColor(1.f, 1.f, 1.f, 0.08f), 24.f, FLinearColor(1.f, 1.f, 1.f, 0.6f), 1.5f);
	Style.Hovered = MakeRoundBrush(FLinearColor(1.f, 1.f, 1.f, 0.2f), 24.f, FLinearColor::White, 1.5f);
	Style.Pressed = MakeRoundBrush(FLinearColor(1.f, 1.f, 1.f, 0.32f), 24.f, FLinearColor::White, 1.5f);
	Style.NormalPadding = FMargin(0.f);
	Style.PressedPadding = FMargin(0.f);
	Button->SetStyle(Style);

	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Button->AddChild(MakeText(Label, 18.f, FLinearColor::White, TEXT("Bold")))))
	{
		LabelSlot->SetPadding(FMargin(30.f, 12.f));
	}
	ActionArea->AddChildToHorizontalBox(Button);
	return Button;
}

void UPhoneWidget::AddScreenText(const FString& Text, float FontSize, const FLinearColor& Color, FName Typeface, float TopPadding)
{
	if (UVerticalBoxSlot* TextSlot = ScreenContent->AddChildToVerticalBox(MakeText(Text, FontSize, Color, Typeface)))
	{
		TextSlot->SetHorizontalAlignment(HAlign_Center);
		TextSlot->SetPadding(FMargin(0.f, TopPadding, 0.f, 0.f));
	}
}

void UPhoneWidget::AddScreenSpacer(bool bFill, float Height)
{
	USpacer* Spacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	Spacer->SetSize(FVector2D(1.f, Height));
	if (UVerticalBoxSlot* SpacerSlot = ScreenContent->AddChildToVerticalBox(Spacer))
	{
		SpacerSlot->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
	}
}
