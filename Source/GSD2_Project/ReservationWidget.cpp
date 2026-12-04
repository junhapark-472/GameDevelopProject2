#include "ReservationWidget.h"
#include "GSD2FunctionLibrary.h"
#include "StoryEvent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
	const FLinearColor DarkText(0.08f, 0.08f, 0.1f);
	const FLinearColor GrayText(0.4f, 0.4f, 0.45f);
}

void UReservationWidget::Setup(AStoryEvent* InOwnerEvent)
{
	OwnerEvent = InOwnerEvent;
	if (!WidgetTree) return;

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Canvas;

	// 화면 가운데 흰색 예약 페이지 (예약 사이트처럼)
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrushColor(FLinearColor(0.96f, 0.96f, 0.95f, 1.f));
	Panel->SetPadding(FMargin(50.f, 36.f));
	if (UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.42f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
	}

	Page = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Page);

	Page->AddChildToVerticalBox(MakeText(TEXT("EXIT? 방탈출 카페  |  예약하기"), 28.f, DarkText));
	if (UVerticalBoxSlot* SubSlot = Page->AddChildToVerticalBox(MakeText(TEXT("공포 테마 전문 방탈출"), 16.f, GrayText)))
	{
		SubSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 20.f));
	}

	AddRow(TEXT("테마"), TEXT("기묘한 집"));
	AddRow(TEXT("위치"), TEXT("구도심 상가 건물 지하 1층"));
	AddRow(TEXT("예약 날짜"), TEXT("오늘"));
	AddRow(TEXT("예약 시간"), TEXT("오후 6:00"));
	AddRow(TEXT("예약자 이름"), TEXT("김상명"));
	AddRow(TEXT("전화번호"), TEXT("010-1234-5678"));

	UButton* ReserveButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	ReserveButton->SetBackgroundColor(FLinearColor(0.55f, 0.05f, 0.05f, 1.f));
	ReserveButton->AddChild(MakeText(TEXT("예약하기"), 22.f, FLinearColor::White));
	ReserveButton->OnClicked.AddDynamic(this, &UReservationWidget::OnReserveClicked);
	if (UVerticalBoxSlot* ButtonSlot = Page->AddChildToVerticalBox(ReserveButton))
	{
		ButtonSlot->SetPadding(FMargin(0.f, 24.f, 0.f, 0.f));
	}
}

void UReservationWidget::AddRow(const FString& Label, const FString& Value)
{
	// "이름표 | 값" 한 줄 (이름과 전화번호는 이미 입력된 상태로 표시)
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	UTextBlock* LabelText = MakeText(Label, 18.f, GrayText);
	LabelText->SetJustification(ETextJustify::Left);
	LabelText->SetMinDesiredWidth(140.f);
	Row->AddChildToHorizontalBox(LabelText);

	UTextBlock* ValueText = MakeText(Value, 18.f, DarkText);
	ValueText->SetJustification(ETextJustify::Left);
	Row->AddChildToHorizontalBox(ValueText);

	if (UVerticalBoxSlot* RowSlot = Page->AddChildToVerticalBox(Row))
	{
		RowSlot->SetPadding(FMargin(0.f, 6.f));
	}
}

void UReservationWidget::OnReserveClicked()
{
	// 마우스 클릭음 + 예약 완료 알림음
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_MouseClick"));
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Notify"));

	// 예약 완료 안내로 바꾼다
	Page->ClearChildren();
	Page->AddChildToVerticalBox(MakeText(TEXT("예약이 정상적으로 접수되었습니다."), 26.f, DarkText));
	if (UVerticalBoxSlot* TimeSlot = Page->AddChildToVerticalBox(MakeText(TEXT("예약 시간: 오늘 오후 6:00"), 20.f, DarkText)))
	{
		TimeSlot->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));
	}
	if (UVerticalBoxSlot* InfoSlot = Page->AddChildToVerticalBox(MakeText(TEXT("EXIT? 방탈출 카페 · 기묘한 집 · 예약자 김상명"), 16.f, GrayText)))
	{
		InfoSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}

	if (OwnerEvent)
	{
		OwnerEvent->OnReserved();
	}
}

UTextBlock* UReservationWidget::MakeText(const FString& Text, float FontSize, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = FontSize;
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetJustification(ETextJustify::Center);
	return Block;
}
