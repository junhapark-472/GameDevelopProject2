#include "StoryWidget.h"
#include "GSD2FunctionLibrary.h"
#include "StoryEvent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UStoryWidget::Setup(AStoryEvent* InOwnerEvent)
{
	OwnerEvent = InOwnerEvent;
	if (!WidgetTree) return;

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Canvas;

	// 1) 화면 전체 검은 판 (암전)
	BlackScreen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	BlackScreen->SetBrushColor(FLinearColor::Black);
	if (UCanvasPanelSlot* BlackSlot = Canvas->AddChildToCanvas(BlackScreen))
	{
		BlackSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		BlackSlot->SetOffsets(FMargin(0.f));
	}
	BlackScreen->SetVisibility(ESlateVisibility::Hidden);

	// 2) 화면 하단 대사창 (이름 + 대사)
	DialogueBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	DialogueBox->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.7f));
	DialogueBox->SetPadding(FMargin(30.f, 16.f));
	if (UCanvasPanelSlot* BoxSlot = Canvas->AddChildToCanvas(DialogueBox))
	{
		BoxSlot->SetAnchors(FAnchors(0.15f, 0.78f, 0.85f, 0.95f));
		BoxSlot->SetOffsets(FMargin(0.f));
	}

	DialogueBox->SetVisibility(ESlateVisibility::Hidden);

	UVerticalBox* DialogueColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	DialogueBox->SetContent(DialogueColumn);

	SpeakerText = MakeText(FText::GetEmpty(), 18.f);
	SpeakerText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.4f)));
	SpeakerText->SetJustification(ETextJustify::Left);
	DialogueColumn->AddChildToVerticalBox(SpeakerText);

	LineText = MakeText(FText::GetEmpty(), 22.f);
	LineText->SetJustification(ETextJustify::Left);
	LineText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* LineSlot = DialogueColumn->AddChildToVerticalBox(LineText))
	{
		LineSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}

	// 2-1) 검은 화면 독백용 흰 글씨 (대사창 없이 하단 가운데)
	NarrationText = MakeText(FText::GetEmpty(), 24.f);
	NarrationText->SetAutoWrapText(true);
	if (UCanvasPanelSlot* NarrationSlot = Canvas->AddChildToCanvas(NarrationText))
	{
		NarrationSlot->SetAnchors(FAnchors(0.1f, 0.8f, 0.9f, 0.92f));
		NarrationSlot->SetOffsets(FMargin(0.f));
	}
	NarrationText->SetVisibility(ESlateVisibility::Hidden);

	// 2-2) 화면 가운데 카드 (휴대폰 화면 등)
	CardBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	CardBox->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.95f));
	CardBox->SetPadding(FMargin(60.f, 50.f));
	if (UCanvasPanelSlot* CardSlot = Canvas->AddChildToCanvas(CardBox))
	{
		CardSlot->SetAnchors(FAnchors(0.5f, 0.4f));
		CardSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		CardSlot->SetAutoSize(true);
	}
	CardText = MakeText(FText::GetEmpty(), 26.f);
	CardBox->SetContent(CardText);
	CardBox->SetVisibility(ESlateVisibility::Collapsed);

	// 3) 화면 가운데 선택지
	ChoiceBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UCanvasPanelSlot* ChoiceSlot = Canvas->AddChildToCanvas(ChoiceBox))
	{
		ChoiceSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		ChoiceSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ChoiceSlot->SetAutoSize(true);
	}
	ChoiceBox->SetVisibility(ESlateVisibility::Collapsed);

	// 4) 화면 가운데 엔딩 제목 + 버튼
	EndingBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UCanvasPanelSlot* EndingSlot = Canvas->AddChildToCanvas(EndingBox))
	{
		EndingSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		EndingSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		EndingSlot->SetAutoSize(true);
	}
	EndingBox->SetVisibility(ESlateVisibility::Collapsed);
}

void UStoryWidget::ShowLine(const FText& Speaker, const FText& Text)
{
	DialogueBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	SpeakerText->SetText(Speaker);
	SpeakerText->SetVisibility(Speaker.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	LineText->SetText(Text);
}

void UStoryWidget::ShowNarration(const FText& Text)
{
	NarrationText->SetText(Text);
	NarrationText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UStoryWidget::HideLine()
{
	DialogueBox->SetVisibility(ESlateVisibility::Hidden);
	NarrationText->SetVisibility(ESlateVisibility::Hidden);
}

void UStoryWidget::ShowCard(const FText& Text)
{
	CardText->SetText(Text);
	CardBox->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UStoryWidget::SetBlack(bool bBlack)
{
	BlackScreen->SetVisibility(bBlack ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}

void UStoryWidget::ShowChoices(const FText& ChoiceA, const FText& ChoiceB)
{
	ChoiceBox->ClearChildren();

	UButton* ButtonA = MakeButton(ChoiceA, 26.f);
	ButtonA->OnClicked.AddDynamic(this, &UStoryWidget::OnChoiceAClicked);
	ChoiceBox->AddChildToVerticalBox(ButtonA);

	// 두 번째 선택지는 있을 때만 (예: 예약 화면은 [예약하기] 하나)
	if (!ChoiceB.IsEmpty())
	{
		UButton* ButtonB = MakeButton(ChoiceB, 26.f);
		ButtonB->OnClicked.AddDynamic(this, &UStoryWidget::OnChoiceBClicked);
		if (UVerticalBoxSlot* SlotB = ChoiceBox->AddChildToVerticalBox(ButtonB))
		{
			SlotB->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));
		}
	}
	ChoiceBox->SetVisibility(ESlateVisibility::Visible);
}

void UStoryWidget::ShowEnding(const FText& Title, const FText& FirstButtonLabel)
{
	SetBlack(true);
	DialogueBox->SetVisibility(ESlateVisibility::Hidden);
	ChoiceBox->SetVisibility(ESlateVisibility::Collapsed);
	EndingBox->ClearChildren();

	UTextBlock* TitleText = MakeText(Title, 56.f);
	EndingBox->AddChildToVerticalBox(TitleText);

	UButton* FirstButton = MakeButton(FirstButtonLabel, 20.f);
	FirstButton->OnClicked.AddDynamic(this, &UStoryWidget::OnEndingFirstClicked);
	if (UVerticalBoxSlot* FirstSlot = EndingBox->AddChildToVerticalBox(FirstButton))
	{
		FirstSlot->SetPadding(FMargin(0.f, 30.f, 0.f, 0.f));
	}

	UButton* QuitButton = MakeButton(FText::FromString(TEXT("게임 종료")), 20.f);
	QuitButton->OnClicked.AddDynamic(this, &UStoryWidget::OnEndingQuitClicked);
	if (UVerticalBoxSlot* QuitSlot = EndingBox->AddChildToVerticalBox(QuitButton))
	{
		QuitSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	}

	EndingBox->SetVisibility(ESlateVisibility::Visible);
}

void UStoryWidget::OnChoiceAClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));
	if (OwnerEvent) OwnerEvent->OnChoice(0);
}

void UStoryWidget::OnChoiceBClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));
	if (OwnerEvent) OwnerEvent->OnChoice(1);
}

void UStoryWidget::OnEndingFirstClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));
	if (OwnerEvent) OwnerEvent->OnEndingButton(0);
}

void UStoryWidget::OnEndingQuitClicked()
{
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));
	if (OwnerEvent) OwnerEvent->OnEndingButton(1);
}

UButton* UStoryWidget::MakeButton(const FText& Label, float FontSize)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(FLinearColor(0.2f, 0.2f, 0.2f, 1.f));
	UTextBlock* LabelText = MakeText(Label, FontSize);
	Button->AddChild(LabelText);
	return Button;
}

UTextBlock* UStoryWidget::MakeText(const FText& Text, float FontSize)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(Text);

	FSlateFontInfo Font = Block->GetFont();
	Font.Size = FontSize;
	Block->SetFont(Font);
	Block->SetJustification(ETextJustify::Center);
	return Block;
}
