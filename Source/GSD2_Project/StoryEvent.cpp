#include "StoryEvent.h"
#include "StoryWidget.h"
#include "PhoneWidget.h"
#include "ReservationWidget.h"
#include "InspectStation.h"
#include "GSD2_ProjectPlayerController.h"
#include "Components/LightComponent.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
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
		// 서서히 밝아지는 장면이면 레벨이 보이기 전에 먼저 검게 해 둔다
		if (FadeInTime > 0.f)
		{
			FadeScreen(1.f, 1.f, 0.f);
		}

		// 맵에 도착하자마자 목표가 보이도록
		UGSD2FunctionLibrary::UpdateObjectiveAndHint(this, StartObjective, FText::GetEmpty());

		// 플레이어와 HUD 가 준비될 시간을 조금 준 뒤 재생 (06강 타이머)
		GetWorldTimerManager().SetTimer(LineTimer, this, &AStoryEvent::Play, FMath::Max(StartDelay, 0.05f), false);
	}
}

void AStoryEvent::FadeScreen(float FromAlpha, float ToAlpha, float Time)
{
	if (AGSD2_ProjectPlayerController* PC = Cast<AGSD2_ProjectPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		PC->FadeScreen(FromAlpha, ToAlpha, Time);
	}
}

void AStoryEvent::Play()
{
	LineIndex = 0;

	APlayerController* MyPC = UGameplayStatics::GetPlayerController(this, 0);
	APawn* MyPawn = UGameplayStatics::GetPlayerPawn(this, 0);

	UGSD2FunctionLibrary::UpdateObjectiveAndHint(this, StartObjective, FText::GetEmpty());

	// 배경음악 / 환경음 / 발소리 바꾸기 (PlayerController 가 반복 재생을 관리)
	if (AGSD2_ProjectPlayerController* GamePC = Cast<AGSD2_ProjectPlayerController>(MyPC))
	{
		if (bStopBGM) GamePC->StopBGM();
		if (BGM) GamePC->PlayBGM(BGM, BGMVolume);
		if (bStopAmbient) GamePC->StopAmbient();
		if (Ambient) GamePC->PlayAmbient(Ambient, AmbientVolume);
		if (FootstepSound) GamePC->SetFootstepSound(FootstepSound);
	}

	// 효과음 (바로 또는 SoundDelay 초 뒤)
	if (EventSound)
	{
		if (SoundDelay > 0.f)
		{
			GetWorldTimerManager().SetTimer(SoundTimer, this, &AStoryEvent::PlayEventSound, SoundDelay, false);
		}
		else
		{
			PlayEventSound();
		}
	}

	// 조명 깜빡임
	if (FlickerLightNames.Num() > 0)
	{
		StartFlicker();
	}

	// 플레이어 위치 옮기기
	if (PlayerMoveTarget && MyPC && MyPawn)
	{
		MyPawn->SetActorLocation(PlayerMoveTarget->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		MyPC->SetControlRotation(PlayerMoveTarget->GetActorRotation());
	}

	// 대상 쪽으로 시점 돌리기 (05강 FindLookAtRotation)
	if (LookAtTarget && MyPC && MyPawn)
	{
		// 12/13: 실제 화면을 찍는 카메라 위치에서 계산 (폰의 눈 위치와 카메라가 달라 조준점이 몇 cm 어긋났었다)
		FVector EyeLocation = MyPawn->GetPawnViewLocation();
		if (MyPC->PlayerCameraManager)
		{
			EyeLocation = MyPC->PlayerCameraManager->GetCameraLocation();
		}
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

	// 검은 화면에서 서서히 밝아지기
	if (FadeInTime > 0.f && !bFadeInStarted)
	{
		bFadeInStarted = true;
		FadeScreen(1.f, 0.f, FadeInTime);
	}

	if (Lines.Num() > 0)
	{
		SetPlayerLocked(bLockPlayer, false);
		// 이동만 막고 시점은 자유롭게 (bLockLook 을 켠 연출만 시점도 고정)
		if (bLockPlayer && !bLockLook)
		{
			if (APlayerController* LookPC = UGameplayStatics::GetPlayerController(this, 0))
			{
				LookPC->ResetIgnoreLookInput();
			}
		}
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

	// 12/13: 시간이 정해진 줄(효과음만 나오는 순간 포함)도 클릭하면 바로 다음 줄로
	// → 기다리던 타이머를 지우고, 건너뛴 효과음은 짧게 줄여서 끈다
	bWaitingClick = false;
	GetWorldTimerManager().ClearTimer(LineTimer);
	StopBeatAudio();
	ShowNextLine();
}

void AStoryEvent::StopBeatAudio()
{
	// 소리가 이미 끝나 사라졌을 수도 있으므로 IsValid 로 확인
	if (IsValid(BeatAudio))
	{
		BeatAudio->FadeOut(0.3f, 0.f);
		BeatAudio = nullptr;
	}
}

void AStoryEvent::ShowNextLine()
{
	if (!Lines.IsValidIndex(LineIndex))
	{
		Finish();
		return;
	}

	const FStoryLine& Line = Lines[LineIndex];

	// 타이머로 넘어온 경우에도 이전 줄의 클릭 대기는 끝낸다
	bWaitingClick = false;
	BeatAudio = nullptr;

	// 글씨가 없는 줄 = 소리만 나오는 순간 (대사창을 숨기고 정해진 시간 뒤 다음 줄로)
	if (Line.Text.IsEmpty())
	{
		// 건너뛸 때 끌 수 있도록 오디오 컴포넌트로 재생 (PlaySound2D 는 중간에 끌 수 없다)
		if (Line.Sound)
		{
			BeatAudio = UGameplayStatics::SpawnSound2D(this, Line.Sound);
		}
		CloseDialogue();
		if (StoryWidget)
		{
			StoryWidget->HideLine();
		}
		++LineIndex;
		GetWorldTimerManager().SetTimer(LineTimer, this, &AStoryEvent::ShowNextLine, Line.Duration > 0.f ? Line.Duration : 1.5f, false);
		bWaitingClick = true;
		return;
	}

	// 대사가 있는 줄의 효과음 (비명 등은 대사를 넘겨도 끝까지 재생)
	if (Line.Sound)
	{
		UGameplayStatics::PlaySound2D(this, Line.Sound);
	}

	ShowDialogueLine(Line.Speaker, Line.Text);

	// 정해진 줄부터 화면 가운데 카드 표시 (예: 휴대폰 배터리 화면)
	if (!CardText.IsEmpty() && LineIndex == CardStartLine)
	{
		GetWidget()->ShowCard(CardText);
	}
	++LineIndex;

	if (Line.Duration > 0.f)
	{
		// 시간이 정해진 줄은 그 시간이 지나면 자동으로 다음 줄 (06강 타이머)
		GetWorldTimerManager().SetTimer(LineTimer, this, &AStoryEvent::ShowNextLine, Line.Duration, false);
	}
	// 어느 줄이든 클릭하면 넘어간다 (12/13 전에는 시간이 정해진 줄은 클릭이 안 먹었다)
	bWaitingClick = true;
}

void AStoryEvent::Finish()
{
	bWaitingClick = false;
	DisableInput(UGameplayStatics::GetPlayerController(this, 0));

	// 서서히 어두워진 뒤(+ 잠깐 검은 화면 유지) 다시 Finish 로 돌아와 나머지를 처리한다
	if (FadeOutTime > 0.f && !bFadeOutDone)
	{
		bFadeOutDone = true;
		CloseDialogue();
		if (StoryWidget)
		{
			StoryWidget->HideLine();
		}
		SetPlayerLocked(true, false);
		FadeScreen(0.f, 1.f, FadeOutTime);
		GetWorldTimerManager().SetTimer(LineTimer, this, &AStoryEvent::Finish, FadeOutTime + 0.3f, false);
		return;
	}
	const bool bWasFadedOut = bFadeOutDone;
	bFadeOutDone = false;
	bFadeInStarted = false;

	// 예약 완료 화면을 이어서 쓰고 있었다면 닫는다
	if (ParentEvent)
	{
		ParentEvent->CloseReservation();
		ParentEvent = nullptr;
	}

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
		AGSD2_ProjectPlayerController* MyPC = Cast<AGSD2_ProjectPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
		for (const FName& ItemID : GiveItems)
		{
			if (Inventory && Inventory->AddItem(ItemID))
			{
				// 아이템 획득 알림 (이름은 데이터 테이블 DT_Items 에서)
				FItemData Data;
				if (MyPC && Inventory->GetItemData(ItemID, Data))
				{
					MyPC->ShowNotice(FText::FromString(Data.DisplayName.ToString() + TEXT(" 획득")));
				}
				UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_ItemPickup"));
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

	// 조작 안내
	if (Tutorials.Num() > 0)
	{
		if (AGSD2_ProjectPlayerController* MyPC = Cast<AGSD2_ProjectPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
		{
			MyPC->ShowTutorials(Tutorials);
		}
	}

	// 다음 레벨로 이동 (검은 화면을 유지한 채로)
	if (!NextLevel.IsNone())
	{
		CloseDialogue();
		GetWidget()->HideLine();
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

	// 예약 화면
	if (bOpenReservation)
	{
		CloseWidget();
		SetPlayerLocked(true, true);

		ReservationWidget = CreateWidget<UReservationWidget>(UGameplayStatics::GetPlayerController(this, 0), UReservationWidget::StaticClass());
		if (ReservationWidget)
		{
			ReservationWidget->Setup(this);
			ReservationWidget->AddToViewport(8); // 페이드 화면(9) 아래
		}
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

	// 어두워진 채로 끝났는데 다음 장면이 스스로 밝아지지 않으면 여기서 밝혀 준다
	if (bWasFadedOut && !(NextEvent && NextEvent->FadeInTime > 0.f && NextEventDelay <= 0.f))
	{
		FadeScreen(1.f, 0.f, 0.6f);
	}

	// 조사 화면으로 바로 들어가기 (예: 서랍을 열면 서랍 속 물건 치우기)
	if (StartInspect)
	{
		if (AGSD2_ProjectPlayerController* MyPC = Cast<AGSD2_ProjectPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
		{
			MyPC->StartInspection(StartInspect);
		}
	}

	if (NextEvent)
	{
		if (NextEventDelay > 0.f)
		{
			GetWorldTimerManager().SetTimer(LineTimer, this, &AStoryEvent::PlayNextEvent, NextEventDelay, false);
		}
		else
		{
			NextEvent->Play();
		}
	}
}

void AStoryEvent::PlayEventSound()
{
	if (!EventSound) return;

	FVector Location;
	bool b3D = false;
	if (bSoundBehindPlayer)
	{
		// 플레이어가 보는 방향의 반대쪽 3m 지점
		if (APawn* MyPawn = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			Location = MyPawn->GetActorLocation() - MyPawn->GetControlRotation().Vector().GetSafeNormal2D() * 300.f;
			b3D = true;
		}
	}
	else if (SoundSource)
	{
		Location = SoundSource->GetActorLocation();
		b3D = true;
	}

	if (b3D)
	{
		UGameplayStatics::PlaySoundAtLocation(this, EventSound, Location, SoundVolume);
	}
	else
	{
		UGameplayStatics::PlaySound2D(this, EventSound, SoundVolume);
	}
}

void AStoryEvent::StartFlicker()
{
	// 이름으로 조명 찾기 (DoorBase 와 같은 방식)
	FlickerLights.Reset();
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(this, AActor::StaticClass(), FoundActors);
	for (AActor* Actor : FoundActors)
	{
		if (Actor && FlickerLightNames.Contains(Actor->GetFName()))
		{
			TArray<ULightComponent*> Lights;
			Actor->GetComponents<ULightComponent>(Lights);
			FlickerLights.Append(Lights);
		}
	}

	FlickerStep = 0;
	GetWorldTimerManager().SetTimer(FlickerTimer, this, &AStoryEvent::UpdateFlicker, 0.09f, true);
}

void AStoryEvent::UpdateFlicker()
{
	// 꺼짐/켜짐을 몇 번 반복한 뒤 원래대로 켠다
	static const bool Pattern[] = { false, true, false, false, true, false, true };
	const int32 Count = UE_ARRAY_COUNT(Pattern);
	const bool bOn = FlickerStep >= Count ? true : Pattern[FlickerStep];

	for (ULightComponent* Light : FlickerLights)
	{
		if (Light)
		{
			Light->SetVisibility(bOn);
		}
	}

	// 맵 조명이 어두운 곳이라 화면도 같이 살짝 어둡게 해서 깜빡임이 잘 보이도록
	FadeScreen(bOn ? 0.f : 0.6f, bOn ? 0.f : 0.6f, 0.f);

	++FlickerStep;
	if (FlickerStep > Count)
	{
		GetWorldTimerManager().ClearTimer(FlickerTimer);
	}
}

void AStoryEvent::PlayNextEvent()
{
	if (NextEvent)
	{
		NextEvent->Play();
	}
}

void AStoryEvent::OnReserved()
{
	// 버튼 클릭 처리 도중이므로 다음 프레임에 이어서 진행
	GetWorldTimerManager().SetTimerForNextTick(this, &AStoryEvent::HandleReserved);
}

void AStoryEvent::HandleReserved()
{
	SetPlayerLocked(true, false);

	// 예약 완료 화면은 그대로 두고, 다음 이벤트(출발 독백)가 끝날 때 닫는다
	if (ReservedEvent)
	{
		ReservedEvent->ParentEvent = this;
		ReservedEvent->Play();
	}
	else
	{
		CloseReservation();
	}
}

void AStoryEvent::CloseReservation()
{
	if (ReservationWidget)
	{
		ReservationWidget->RemoveFromParent();
		ReservationWidget = nullptr;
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
	// 검은 화면 독백은 대사창 없이 흰 글씨로 (기획서 2단계)
	if (bNarration)
	{
		GetWidget()->ShowNarration(Text);
		return;
	}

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
