#include "StoryEvent.h"
#include "StoryWidget.h"
#include "PhoneWidget.h"
#include "DoorBase.h"
#include "GSD2FunctionLibrary.h"
#include "GSD2GameInstance.h"
#include "InventoryComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TimerManager.h"
#include "Components/InputComponent.h"
#include "Components/TextBlock.h"
#include "Blueprint/UserWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/KismetMathLibrary.h"
#include "Camera/PlayerCameraManager.h"

AStoryEvent::AStoryEvent()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// 대사창은 준하 님 위젯 블루프린트(WBP_Dialogue)를 그대로 사용
	static ConstructorHelpers::FClassFinder<UUserWidget> DialogueClass(TEXT("/Game/UI/WBP_Dialogue"));
	if (DialogueClass.Succeeded())
	{
		DialogueWidgetClass = DialogueClass.Class;
	}
}

void AStoryEvent::BeginPlay()
{
	Super::BeginPlay();

	if (bPlayOnStart)
	{
		// 플레이어와 HUD 가 준비될 시간을 조금 준 뒤 재생 (06강 타이머)
		GetWorldTimerManager().SetTimer(LineTimer, this, &AStoryEvent::Play, 0.3f, false);
	}
}

void AStoryEvent::Play()
{
	LineIndex = 0;

	APlayerController* MyPC = UGameplayStatics::GetPlayerController(this, 0);
	APawn* MyPawn = UGameplayStatics::GetPlayerPawn(this, 0);

	UGSD2FunctionLibrary::UpdateObjectiveAndHint(this, StartObjective, FText::GetEmpty());

	// 플레이어 위치 옮기기
	if (PlayerMoveTarget && MyPC && MyPawn)
	{
		MyPawn->SetActorLocation(PlayerMoveTarget->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		MyPC->SetControlRotation(PlayerMoveTarget->GetActorRotation());
	}

	// 대상 쪽으로 시점 돌리기 (05강 FindLookAtRotation)
	if (LookAtTarget && MyPC && MyPawn)
	{
		const FVector EyeLocation = MyPawn->GetPawnViewLocation();
		MyPC->SetControlRotation(UKismetMathLibrary::FindLookAtRotation(EyeLocation, LookAtTarget->GetActorLocation()));
	}

	// 카메라 전환 (InspectStation 과 같은 SetViewTargetWithBlend)
	if (ViewTarget)
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->SetViewTargetWithBlend(ViewTarget, 0.f);
		}
	}

	if (Lines.Num() > 0)
	{
		SetPlayerLocked(bLockPlayer, false);
		GetWidget()->SetBlack(bBlackScreen);

		// 마우스 왼쪽 버튼으로 대사 넘기기 (04강 키 바인딩)
		APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
		EnableInput(PC);
		if (InputComponent && !bClickBound)
		{
			InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AStoryEvent::OnClickNext).bConsumeInput = false;
			bClickBound = true;
		}
	}
	ShowNextLine();
}

void AStoryEvent::OnClickNext()
{
	if (!bWaitingClick) return;

	bWaitingClick = false;
	ShowNextLine();
}

void AStoryEvent::ShowNextLine()
{
	if (!Lines.IsValidIndex(LineIndex))
	{
		Finish();
		return;
	}

	const FStoryLine& Line = Lines[LineIndex];
	ShowDialogueLine(Line.Speaker, Line.Text);
	++LineIndex;

	if (Line.Duration > 0.f)
	{
		// 시간이 정해진 줄은 그 시간이 지나면 자동으로 다음 줄 (06강 타이머)
		GetWorldTimerManager().SetTimer(LineTimer, this, &AStoryEvent::ShowNextLine, Line.Duration, false);
	}
	else
	{
		// 나머지는 클릭을 기다린다
		bWaitingClick = true;
	}
}

void AStoryEvent::Finish()
{
	bWaitingClick = false;
	DisableInput(UGameplayStatics::GetPlayerController(this, 0));

	// 진행 표시 / 목표 / 힌트
	UGSD2FunctionLibrary::SetProgressFlag(this, FinishFlag);
	UGSD2FunctionLibrary::UpdateObjectiveAndHint(this, NextObjective, NextHint);

	if (bRadioNormal)
	{
		if (UGSD2GameInstance* GameInstance = Cast<UGSD2GameInstance>(UGameplayStatics::GetGameInstance(this)))
		{
			GameInstance->SetRadioNoiseOnly(false);
		}
	}

	if (bRadioNoiseOnly)
	{
		if (UGSD2GameInstance* GameInstance = Cast<UGSD2GameInstance>(UGameplayStatics::GetGameInstance(this)))
		{
			GameInstance->SetRadioNoiseOnly(true);
		}
	}

	// 아이템 지급
	if (GiveItems.Num() > 0)
	{
		APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
		UInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
		for (const FName& ItemID : GiveItems)
		{
			if (Inventory)
			{
				Inventory->AddItem(ItemID);
			}
		}
	}

	// 아이템 빼기
	if (RemoveItems.Num() > 0)
	{
		APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
		UInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
		for (const FName& ItemID : RemoveItems)
		{
			if (Inventory)
			{
				Inventory->RemoveItem(ItemID);
			}
		}
	}

	// 맵 액터 숨기기 / 다시 보이기 (이름으로 찾기)
	if (HideActorNames.Num() > 0 || ShowActorNames.Num() > 0)
	{
		TArray<AActor*> FoundActors;
		UGameplayStatics::GetAllActorsOfClass(this, AActor::StaticClass(), FoundActors);
		for (AActor* Actor : FoundActors)
		{
			if (!Actor) continue;

			if (HideActorNames.Contains(Actor->GetFName()))
			{
				Actor->SetActorHiddenInGame(true);
				Actor->SetActorEnableCollision(false);
			}
			else if (ShowActorNames.Contains(Actor->GetFName()))
			{
				Actor->SetActorHiddenInGame(false);
				Actor->SetActorEnableCollision(true);
			}
		}
	}

	for (ADoorBase* Door : UnlockDoors)
	{
		if (Door)
		{
			Door->Unlock();
		}
	}

	// 다음 레벨로 이동 (검은 화면을 유지한 채로)
	if (!NextLevel.IsNone())
	{
		GetWidget()->SetBlack(true);
		UGameplayStatics::OpenLevel(this, NextLevel);
		return;
	}

	// 엔딩 화면 (메인 메뉴도 같은 화면을 쓴다)
	if (!EndingTitle.IsEmpty())
	{
		FText FirstLabel = FirstButtonText;
		if (FirstLabel.IsEmpty())
		{
			FirstLabel = FText::FromString(RetryEvent ? TEXT("선택지로 돌아가기") : TEXT("처음부터 다시하기"));
		}

		CloseDialogue();
		SetPlayerLocked(true, true);
		GetWidget()->ShowEnding(EndingTitle, FirstLabel);
		return;
	}

	// 선택지
	if (ChoiceEventA || ChoiceEventB)
	{
		ShowChoicesOnly();
		return;
	}

	// 휴대폰 화면
	if (bOpenPhone)
	{
		CloseWidget();
		SetPlayerLocked(true, true);

		APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
		UInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
		const bool bHasBattery = !bRequireBattery || (Inventory && Inventory->HasItem(TEXT("Battery")));

		PhoneWidget = CreateWidget<UPhoneWidget>(UGameplayStatics::GetPlayerController(this, 0), UPhoneWidget::StaticClass());
		if (PhoneWidget)
		{
			PhoneWidget->Setup(this, bHasBattery);
			PhoneWidget->AddToViewport(10);
		}
		return;
	}

	CloseWidget();
	SetPlayerLocked(false, false);
	RestoreView();

	if (NextEvent)
	{
		NextEvent->Play();
	}
}

void AStoryEvent::RestoreView()
{
	if (!ViewTarget) return;

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->SetViewTargetWithBlend(PC->GetPawn(), 0.f);
	}
}

void AStoryEvent::ShowChoicesOnly()
{
	SetPlayerLocked(true, true);
	GetWidget()->SetBlack(bBlackScreen);
	GetWidget()->ShowChoices(ChoiceTextA, ChoiceTextB);
}

void AStoryEvent::OnChoice(int32 Index)
{
	PendingIndex = Index;
	GetWorldTimerManager().SetTimerForNextTick(this, &AStoryEvent::HandleChoice);
}

void AStoryEvent::HandleChoice()
{
	const int32 Index = PendingIndex;
	CloseWidget();
	SetPlayerLocked(false, false);

	AStoryEvent* Chosen = (Index == 0) ? ChoiceEventA.Get() : ChoiceEventB.Get();
	if (Chosen)
	{
		Chosen->Play();
	}
}

void AStoryEvent::OnEndingButton(int32 Index)
{
	PendingIndex = Index;
	GetWorldTimerManager().SetTimerForNextTick(this, &AStoryEvent::HandleEndingButton);
}

void AStoryEvent::HandleEndingButton()
{
	const int32 Index = PendingIndex;
	if (Index == 0)
	{
		if (FirstButtonEvent)
		{
			// 메인 메뉴 [새 게임] 등
			CloseWidget();
			SetPlayerLocked(false, false);
			FirstButtonEvent->Play();
		}
		else if (RetryEvent)
		{
			// 선택지로 돌아가기
			CloseWidget();
			RetryEvent->ShowChoicesOnly();
		}
		else
		{
			// 처음부터 다시하기 (메인 메뉴가 생기면 메인 메뉴로 바꿀 것)
			if (UGSD2GameInstance* GameInstance = Cast<UGSD2GameInstance>(UGameplayStatics::GetGameInstance(this)))
			{
				GameInstance->ResetProgress();
			}
			const FName LevelToOpen = RestartLevel.IsNone() ? FName(*UGameplayStatics::GetCurrentLevelName(this)) : RestartLevel;
			UGameplayStatics::OpenLevel(this, LevelToOpen);
		}
		return;
	}

	// 게임 종료
	UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false);
}

void AStoryEvent::OnPhoneCalled()
{
	if (PhoneWidget)
	{
		PhoneWidget->RemoveFromParent();
		PhoneWidget = nullptr;
	}
	SetPlayerLocked(false, false);

	if (PhoneCallEvent)
	{
		PhoneCallEvent->Play();
	}
}

void AStoryEvent::SetPlayerLocked(bool bLocked, bool bShowCursor)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC) return;

	PC->SetIgnoreMoveInput(bLocked);
	PC->SetIgnoreLookInput(bLocked);
	PC->bShowMouseCursor = bShowCursor;

	if (bShowCursor)
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
	}

	if (!bLocked)
	{
		// SetIgnore... 는 누적되므로 완전히 풀어 준다
		PC->ResetIgnoreMoveInput();
		PC->ResetIgnoreLookInput();
	}
}

UStoryWidget* AStoryEvent::GetWidget()
{
	if (!StoryWidget)
	{
		StoryWidget = CreateWidget<UStoryWidget>(UGameplayStatics::GetPlayerController(this, 0), UStoryWidget::StaticClass());
		StoryWidget->Setup(this);
		StoryWidget->AddToViewport(10);
	}
	return StoryWidget;
}

void AStoryEvent::ShowDialogueLine(const FText& Speaker, const FText& Text)
{
	// 위젯 블루프린트가 없으면 StoryWidget 의 기본 대사창 사용
	if (!DialogueWidgetClass)
	{
		GetWidget()->ShowLine(Speaker, Text);
		return;
	}

	GetWidget(); // 검은 화면 / 선택지 화면은 StoryWidget 이 담당

	if (!DialogueWidget)
	{
		DialogueWidget = CreateWidget<UUserWidget>(UGameplayStatics::GetPlayerController(this, 0), DialogueWidgetClass);
		DialogueWidget->AddToViewport(11); // 검은 화면(StoryWidget) 위에 표시
		// 대사 넘기기는 마우스 왼쪽 클릭(OnClickNext)으로 하므로, 대사창은 클릭을 받지 않게 한다
		DialogueWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	// 08강 BindWidget 과 같은 방식: 위젯 블루프린트 안의 글자칸을 이름으로 찾는다
	if (UTextBlock* SpeakerText = Cast<UTextBlock>(DialogueWidget->GetWidgetFromName(TEXT("SpeakerText"))))
	{
		SpeakerText->SetText(Speaker);
		SpeakerText->SetVisibility(Speaker.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (UTextBlock* LineText = Cast<UTextBlock>(DialogueWidget->GetWidgetFromName(TEXT("LineText"))))
	{
		LineText->SetText(Text);
	}
}

void AStoryEvent::CloseDialogue()
{
	if (DialogueWidget)
	{
		DialogueWidget->RemoveFromParent();
		DialogueWidget = nullptr;
	}
}

void AStoryEvent::CloseWidget()
{
	CloseDialogue();

	if (StoryWidget)
	{
		StoryWidget->RemoveFromParent();
		StoryWidget = nullptr;
	}
}
