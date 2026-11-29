#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InventoryWidget.generated.h"

class UInventoryComponent;
class UButton;
class UTextBlock;
class UVerticalBox;

// E 키 인벤토리 화면 (08강 UMG)
// - 가진 아이템을 버튼으로 보여주고, 두 개를 골라 [결합하기], 하나를 골라 [분리하기]
// - 실제 아이템 처리는 준하 님 InventoryComponent (CombineItems / SplitItem) 를 그대로 사용
// - 결합/분리하면 "Combined_결과아이템" / "Split_아이템" 진행 표시를 남겨서 이야기 이벤트가 이어지게 한다
UCLASS()
class GSD2_PROJECT_API UInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UInventoryComponent* InInventory);

protected:
	UFUNCTION()
	void OnItemClicked();

	UFUNCTION()
	void OnCombineClicked();

	UFUNCTION()
	void OnSplitClicked();

	UFUNCTION()
	void OnCloseClicked();

private:
	// 아이템 목록 다시 그리기
	void Refresh();
	UButton* MakeButton(const FText& Label);
	UTextBlock* MakeText(const FText& Text, float FontSize);

	UPROPERTY(Transient)
	TObjectPtr<UInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ItemList;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InfoText;

	// 아이템 버튼 (ItemIDs 와 같은 순서)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> ItemButtons;

	TArray<FName> ItemIDs;

	// 고른 아이템 (최대 2개)
	TArray<FName> Selected;
};
