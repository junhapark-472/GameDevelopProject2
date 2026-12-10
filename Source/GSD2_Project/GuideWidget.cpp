#include "GuideWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"

void UGuideWidget::Setup()
{
	if (!WidgetTree) return;

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Canvas;

	// 화면 전체 검은 판 (처음에는 투명)
	FadeBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	if (UCanvasPanelSlot* FadeSlot = Canvas->AddChildToCanvas(FadeBorder))
	{
		FadeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		FadeSlot->SetOffsets(FMargin(0.f));
	}
	SetFadeAlpha(0.f);

	TutorialBox = MakeBox(Canvas, 0.16f, TutorialText, 22.f);
	NoticeBox = MakeBox(Canvas, 0.25f, NoticeText, 18.f);
	NoticeText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.4f)));
}

UBorder* UGuideWidget::MakeBox(UCanvasPanel* Canvas, float AnchorY, TObjectPtr<UTextBlock>& OutText, float FontSize)
{
	// 반투명 검은 상자 + 가운데 흰 글씨
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Box->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	Box->SetPadding(FMargin(24.f, 10.f));
	if (UCanvasPanelSlot* BoxSlot = Canvas->AddChildToCanvas(Box))
	{
		BoxSlot->SetAnchors(FAnchors(0.5f, AnchorY));
		BoxSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		BoxSlot->SetAutoSize(true);
	}

	OutText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = OutText->GetFont();
	Font.Size = FontSize;
	OutText->SetFont(Font);
	OutText->SetJustification(ETextJustify::Center);
	Box->SetContent(OutText);

	Box->SetVisibility(ESlateVisibility::Collapsed);
	return Box;
}

void UGuideWidget::SetFadeAlpha(float Alpha)
{
	FadeBorder->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, Alpha));
	FadeBorder->SetVisibility(Alpha > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UGuideWidget::ShowTutorial(const FText& Text)
{
	TutorialText->SetText(Text);
	TutorialBox->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UGuideWidget::HideTutorial()
{
	TutorialBox->SetVisibility(ESlateVisibility::Collapsed);
}

void UGuideWidget::ShowNotice(const FText& Text)
{
	NoticeText->SetText(Text);
	NoticeBox->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UGuideWidget::HideNotice()
{
	NoticeBox->SetVisibility(ESlateVisibility::Collapsed);
}
