#include "InventoryWidget.h"
#include "InventoryComponent.h"
#include "GSD2FunctionLibrary.h"
#include "GSD2_ProjectPlayerController.h"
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

void UInventoryWidget::Setup(UInventoryComponent* InInventory)
{
	Inventory = InInventory;
	if (!WidgetTree) return;

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Canvas;

	// 화면 가운데 어두운 판
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	Panel->SetPadding(FMargin(30.f, 20.f));
	if (UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
	}

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Column);

	Column->AddChildToVerticalBox(MakeText(FText::FromString(TEXT("인벤토리")), 28.f));

	ItemList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UVerticalBoxSlot* ListSlot = Column->AddChildToVerticalBox(ItemList))
	{
		ListSlot->SetPadding(FMargin(0.f, 16.f));
	}

	InfoText = MakeText(FText::GetEmpty(), 16.f);
	InfoText->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(InfoText);

	// 아래쪽 버튼 줄
	UHorizontalBox* ButtonRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(ButtonRow))
	{
		RowSlot->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));
	}

	UButton* CombineButton = MakeButton(FText::FromString(TEXT("결합하기")));
	CombineButton->OnClicked.AddDynamic(this, &UInventoryWidget::OnCombineClicked);
	ButtonRow->AddChildToHorizontalBox(CombineButton);

	UButton* SplitButton = MakeButton(FText::FromString(TEXT("분리하기")));
	SplitButton->OnClicked.AddDynamic(this, &UInventoryWidget::OnSplitClicked);
	if (UHorizontalBoxSlot* SplitSlot = ButtonRow->AddChildToHorizontalBox(SplitButton))
	{
		SplitSlot->SetPadding(FMargin(10.f, 0.f));
	}

	UButton* CloseButton = MakeButton(FText::FromString(TEXT("닫기")));
	CloseButton->OnClicked.AddDynamic(this, &UInventoryWidget::OnCloseClicked);
	ButtonRow->AddChildToHorizontalBox(CloseButton);

	Refresh();
}

void UInventoryWidget::Refresh()
{
	ItemList->ClearChildren();
	ItemButtons.Empty();
	ItemIDs = Inventory ? Inventory->GetItems() : TArray<FName>();

	if (ItemIDs.Num() == 0)
	{
		ItemList->AddChildToVerticalBox(MakeText(FText::FromString(TEXT("(비어 있음)")), 18.f));
	}

	for (const FName& ItemID : ItemIDs)
	{
		// 데이터 테이블(DT_Items)의 이름을 보여주고, 없으면 아이템 ID 그대로
		FItemData Data;
		const FText Name = Inventory->GetItemData(ItemID, Data) ? Data.DisplayName : FText::FromName(ItemID);

		UButton* Button = MakeButton(Name);
		Button->OnClicked.AddDynamic(this, &UInventoryWidget::OnItemClicked);

		// 고른 아이템은 밝게 표시
		if (Selected.Contains(ItemID))
		{
			Button->SetBackgroundColor(FLinearColor(0.9f, 0.7f, 0.2f, 1.f));
		}

		if (UVerticalBoxSlot* ItemSlot = ItemList->AddChildToVerticalBox(Button))
		{
			ItemSlot->SetPadding(FMargin(0.f, 3.f));
		}
		ItemButtons.Add(Button);
	}
}

void UInventoryWidget::OnItemClicked()
{
	// OnClicked 는 어떤 버튼인지 알려주지 않으므로, 마우스가 올라가 있는 버튼을 찾는다
	for (int32 Index = 0; Index < ItemButtons.Num(); ++Index)
	{
		if (!ItemButtons[Index] || !ItemButtons[Index]->IsHovered()) continue;

		UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));

		const FName ItemID = ItemIDs[Index];
		if (Selected.Contains(ItemID))
		{
			Selected.Remove(ItemID);
		}
		else
		{
			// 최대 2개까지 고를 수 있고, 세 번째를 고르면 가장 먼저 고른 것을 뺀다
			if (Selected.Num() >= 2)
			{
				Selected.RemoveAt(0);
			}
			Selected.Add(ItemID);
		}

		FItemData Data;
		InfoText->SetText(Inventory->GetItemData(ItemID, Data) ? Data.Description : FText::GetEmpty());
		break;
	}
	Refresh();
}

void UInventoryWidget::OnCombineClicked()
{
	if (Selected.Num() != 2)
	{
		InfoText->SetText(FText::FromString(TEXT("결합할 아이템 두 개를 골라 주세요.")));
		return;
	}

	const TArray<FName> Before = Inventory->GetItems();
	if (Inventory->CombineItems(Selected[0], Selected[1]))
	{
		// 새로 생긴 아이템 = 결합 결과
		for (const FName& ItemID : Inventory->GetItems())
		{
			if (!Before.Contains(ItemID))
			{
				UGSD2FunctionLibrary::SetProgressFlag(this, FName(*(TEXT("Combined_") + ItemID.ToString())));
			}
		}
		UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_Combine"));
		InfoText->SetText(FText::FromString(TEXT("아이템을 결합했다.")));
	}
	else
	{
		InfoText->SetText(FText::FromString(TEXT("이 둘은 결합할 수 없다.")));
	}

	Selected.Empty();
	Refresh();
}

void UInventoryWidget::OnSplitClicked()
{
	if (Selected.Num() != 1)
	{
		InfoText->SetText(FText::FromString(TEXT("분리할 아이템 하나를 골라 주세요.")));
		return;
	}

	if (Inventory->SplitItem(Selected[0]))
	{
		UGSD2FunctionLibrary::SetProgressFlag(this, FName(*(TEXT("Split_") + Selected[0].ToString())));
		UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_Combine"));
		InfoText->SetText(FText::FromString(TEXT("아이템을 분리했다.")));
	}
	else
	{
		InfoText->SetText(FText::FromString(TEXT("분리할 수 없는 아이템이다.")));
	}

	Selected.Empty();
	Refresh();
}

void UInventoryWidget::OnCloseClicked()
{
	if (AGSD2_ProjectPlayerController* PC = Cast<AGSD2_ProjectPlayerController>(GetOwningPlayer()))
	{
		PC->ToggleInventory();
	}
}

UButton* UInventoryWidget::MakeButton(const FText& Label)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(FLinearColor(0.25f, 0.25f, 0.25f, 1.f));
	Button->AddChild(MakeText(Label, 20.f));
	return Button;
}

UTextBlock* UInventoryWidget::MakeText(const FText& Text, float FontSize)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(Text);

	FSlateFontInfo Font = Block->GetFont();
	Font.Size = FontSize;
	Block->SetFont(Font);
	Block->SetJustification(ETextJustify::Center);
	return Block;
}
