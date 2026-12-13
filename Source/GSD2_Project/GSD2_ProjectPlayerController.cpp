// Copyright Epic Games, Inc. All Rights Reserved.


#include "GSD2_ProjectPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "GSD2_ProjectCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "GSD2_Project.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "GameHUDWidget.h"
#include "InteractionComponent.h"
#include "InspectStation.h"
#include "Components/InputComponent.h"
#include "GameFramework/Pawn.h"
#include "InventoryComponent.h"
#include "InventoryWidget.h"
#include "Components/TextBlock.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "StoryTrigger.h"
#include "StoryEvent.h"
#include "GSD2FunctionLibrary.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "PauseWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "GSD2GameInstance.h"
#include "AudioDevice.h"

// 설정 값 (일시정지 화면에서 바꾼다)
float AGSD2_ProjectPlayerController::MasterVolume = 1.f;
float AGSD2_ProjectPlayerController::MouseSensitivity = 1.f;

AGSD2_ProjectPlayerController::AGSD2_ProjectPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AGSD2_ProjectCameraManager::StaticClass();

	// 독백도 준하 님 대사창(WBP_Dialogue)으로 표시
	static ConstructorHelpers::FClassFinder<UUserWidget> DialogueClass(TEXT("/Game/UI/WBP_Dialogue"));
	if (DialogueClass.Succeeded())
	{
		SubtitleWidgetClass = DialogueClass.Class;
	}
}

void AGSD2_ProjectPlayerController::ShowSubtitle(const FText& Speaker, const FText& Text, float Duration)
{
	if (!SubtitleWidgetClass) return;

	if (!SubtitleWidget)
	{
		SubtitleWidget = CreateWidget<UUserWidget>(this, SubtitleWidgetClass);
		SubtitleWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (!SubtitleWidget->IsInViewport())
	{
		SubtitleWidget->AddToViewport(12);
	}

	// 위젯 블루프린트 안의 글자칸을 이름으로 찾아 내용 넣기
	if (UTextBlock* SpeakerText = Cast<UTextBlock>(SubtitleWidget->GetWidgetFromName(TEXT("SpeakerText"))))
	{
		SpeakerText->SetText(Speaker);
	}
	if (UTextBlock* LineText = Cast<UTextBlock>(SubtitleWidget->GetWidgetFromName(TEXT("LineText"))))
	{
		LineText->SetText(Text);
	}

	// Duration 초 뒤에 닫기 (06강 타이머)
	GetWorldTimerManager().SetTimer(SubtitleTimer, this, &AGSD2_ProjectPlayerController::HideSubtitle, Duration, false);
}

void AGSD2_ProjectPlayerController::HideSubtitle()
{
	if (SubtitleWidget)
	{
		SubtitleWidget->RemoveFromParent();
	}
}

UGuideWidget* AGSD2_ProjectPlayerController::GetGuide()
{
	if (!GuideWidget)
	{
		GuideWidget = CreateWidget<UGuideWidget>(this, UGuideWidget::StaticClass());
		GuideWidget->Setup();
		GuideWidget->AddToViewport(9); // HUD·인벤토리보다 위, 이야기 화면(10)·대사창(11)보다 아래
	}
	return GuideWidget;
}

void AGSD2_ProjectPlayerController::ShowTutorials(const TArray<FTutorialStep>& Steps)
{
	if (Steps.Num() == 0) return;

	TutorialQueue.Append(Steps);
	if (!bTutorialShowing && !GetWorldTimerManager().IsTimerActive(TutorialNextTimer))
	{
		ShowNextTutorial();
	}
}

void AGSD2_ProjectPlayerController::ShowNextTutorial()
{
	if (TutorialQueue.Num() == 0)
	{
		bTutorialShowing = false;
		GetGuide()->HideTutorial();
		return;
	}

	bTutorialShowing = true;
	TutorialElapsed = 0.f;
	GetGuide()->ShowTutorial(TutorialQueue[0].Text);
}

void AGSD2_ProjectPlayerController::CheckTutorial(float DeltaTime)
{
	if (!bTutorialShowing || TutorialQueue.Num() == 0) return;

	const FTutorialStep& Step = TutorialQueue[0];
	TutorialElapsed += DeltaTime;

	bool bDone = Step.Duration > 0.f && TutorialElapsed >= Step.Duration;
	for (const FKey& Key : Step.HideKeys)
	{
		if (Key == EKeys::Mouse2D)
		{
			// 마우스를 움직였는지
			float DeltaX = 0.f, DeltaY = 0.f;
			GetInputMouseDelta(DeltaX, DeltaY);
			if (FMath::Abs(DeltaX) + FMath::Abs(DeltaY) > 0.f) bDone = true;
		}
		else if (WasInputKeyJustPressed(Key) || IsInputKeyDown(Key))
		{
			// 짧게 눌러도 놓치지 않도록 "방금 눌렀는지"도 같이 본다
			bDone = true;
		}
	}

	if (bDone)
	{
		// 조작을 확인했으면 잠깐 뒤에 지우고 다음 안내로
		bTutorialShowing = false;
		TutorialQueue.RemoveAt(0);
		GetWorldTimerManager().SetTimer(TutorialNextTimer, this, &AGSD2_ProjectPlayerController::ShowNextTutorial, 1.f, false);
	}
}

void AGSD2_ProjectPlayerController::ShowNotice(const FText& Text, float Duration)
{
	if (Text.IsEmpty()) return;

	GetGuide()->ShowNotice(Text);
	GetWorldTimerManager().SetTimer(NoticeTimer, this, &AGSD2_ProjectPlayerController::HideNotice, Duration, false);
}

void AGSD2_ProjectPlayerController::FadeScreen(float FromAlpha, float ToAlpha, float Time)
{
	FadeFrom = FromAlpha;
	FadeTo = ToAlpha;
	FadeDuration = Time;
	FadeStartTime = GetWorld()->GetTimeSeconds();

	GetGuide()->SetFadeAlpha(Time > 0.f ? FromAlpha : ToAlpha);
	if (Time > 0.f)
	{
		// 0.02초마다 진하기를 조금씩 바꾼다 (06강 타이머)
		GetWorldTimerManager().SetTimer(FadeTimer, this, &AGSD2_ProjectPlayerController::UpdateFade, 0.02f, true);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(FadeTimer);
	}
}

void AGSD2_ProjectPlayerController::UpdateFade()
{
	const float Alpha = FMath::Clamp((GetWorld()->GetTimeSeconds() - FadeStartTime) / FadeDuration, 0.f, 1.f);
	GetGuide()->SetFadeAlpha(FMath::Lerp(FadeFrom, FadeTo, Alpha));

	if (Alpha >= 1.f)
	{
		GetWorldTimerManager().ClearTimer(FadeTimer);
	}
}

void AGSD2_ProjectPlayerController::HideNotice()
{
	if (GuideWidget)
	{
		GuideWidget->HideNotice();
	}
}

void AGSD2_ProjectPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// 저장해 둔 볼륨 다시 적용 (레벨이 바뀌어도 유지)
	SetMasterVolume(MasterVolume);

	// 게임 화면 HUD (조준점, 상호작용 안내) 생성
	if (IsLocalPlayerController() && BP_HUDWidget)
	{
		HUDWidget = CreateWidget<UGameHUDWidget>(this, BP_HUDWidget);
		if (HUDWidget)
		{
			HUDWidget->AddToViewport();
		}
	}

	
	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogGSD2_Project, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AGSD2_ProjectPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	// 조작 안내: 해당 키를 눌렀는지 매 프레임 검사
	CheckTutorial(DeltaTime);

	// 발소리
	UpdateFootsteps();

	if (!HUDWidget) return;

	UpdateHUDVisibility(DeltaTime);
	if (IsInspecting()) return;

	// 캐릭터의 InteractionComponent 로 지금 바라보는 대상을 찾아 HUD 에 전달
	const APawn* ControlledPawn = GetPawn();
	const UInteractionComponent* Interaction = ControlledPawn ? ControlledPawn->FindComponentByClass<UInteractionComponent>() : nullptr;
	AInteractableBase* Target = Interaction ? Interaction->FindInteractable() : nullptr;
	HUDWidget->UpdateInteractPrompt(Target);

	// 다른 화면(조사 화면 등)이 열리고 닫히는지
	UpdateOtherScreen(Target);

	// 처음 시선을 맞췄을 때 조작 안내 (기획서: 휴대폰에 시선을 맞추면 "F키를 눌러 상호작용할 수 있다.")
	AStoryTrigger* Trigger = Cast<AStoryTrigger>(Target);
	if (Trigger && !Trigger->FocusTutorial.Text.IsEmpty() && !Trigger->bFocusTutorialShown && !Trigger->GetPromptText().IsEmpty())
	{
		Trigger->bFocusTutorialShown = true;
		ShowTutorials({ Trigger->FocusTutorial });
	}
}

void AGSD2_ProjectPlayerController::UpdateOtherScreen(AActor* FocusActor)
{
	// 마우스 커서가 보이는데 내 조사 화면/인벤토리가 아니면 "다른 화면이 열린 상태"로 본다
	const bool bOpen = bShowMouseCursor && !IsInspecting() && !InventoryWidget;

	if (!bOpen)
	{
		if (bOtherScreenOpen)
		{
			// 방금 닫힘 → "After_이벤트이름" 태그의 이벤트를 한 번만 재생
			bOtherScreenOpen = false;
			if (OpenedScreenActor)
			{
				for (const FName& Tag : OpenedScreenActor->Tags)
				{
					const FString TagText = Tag.ToString();
					if (!TagText.StartsWith(TEXT("After_"))) continue;

					const FName EventName(*TagText.RightChop(6));
					if (PlayedAfterEvents.Contains(EventName)) continue;
					PlayedAfterEvents.Add(EventName);

					TArray<AActor*> Events;
					UGameplayStatics::GetAllActorsOfClass(this, AStoryEvent::StaticClass(), Events);
					for (AActor* Event : Events)
					{
						if (Event->GetFName() == EventName)
						{
							Cast<AStoryEvent>(Event)->Play();
						}
					}
				}
			}
			OpenedScreenActor = nullptr;
		}
		LastFocusActor = FocusActor;
		return;
	}

	if (!bOtherScreenOpen)
	{
		// 방금 열림 → 직전에 바라보던 물건의 "SFX_사운드이름" 태그 효과음
		bOtherScreenOpen = true;
		OpenedScreenActor = LastFocusActor;
		if (OpenedScreenActor)
		{
			for (const FName& Tag : OpenedScreenActor->Tags)
			{
				const FString TagText = Tag.ToString();
				if (TagText.StartsWith(TEXT("SFX_")))
				{
					UGSD2FunctionLibrary::PlaySFX(this, FName(*TagText.RightChop(4)));
				}
			}
		}
	}
}

void AGSD2_ProjectPlayerController::PlayBGM(USoundBase* Sound, float Volume)
{
	StopBGM();
	// 14강: 2D 사운드를 만들어 재생하고 오디오 컴포넌트를 받아 둔다 (나중에 서서히 끄기 위해)
	BGMAudio = UGameplayStatics::SpawnSound2D(this, Sound, Volume);
	if (BGMAudio)
	{
		BGMAudio->FadeIn(2.f, Volume);
	}
}

void AGSD2_ProjectPlayerController::StopBGM()
{
	if (BGMAudio)
	{
		BGMAudio->FadeOut(2.f, 0.f);
		BGMAudio = nullptr;
	}
}

void AGSD2_ProjectPlayerController::PlayAmbient(USoundBase* Sound, float Volume)
{
	StopAmbient();
	AmbientAudio = UGameplayStatics::SpawnSound2D(this, Sound, Volume);
	if (AmbientAudio)
	{
		AmbientAudio->FadeIn(2.f, Volume);
	}
}

void AGSD2_ProjectPlayerController::StopAmbient()
{
	if (AmbientAudio)
	{
		AmbientAudio->FadeOut(2.f, 0.f);
		AmbientAudio = nullptr;
	}
}

void AGSD2_ProjectPlayerController::SetFootstepSound(USoundBase* Sound)
{
	if (FootstepAudio)
	{
		FootstepAudio->Stop();
		FootstepAudio->DestroyComponent();
	}
	// 자동으로 지워지지 않게 만들어 두고, 걸을 때만 켠다
	FootstepAudio = UGameplayStatics::SpawnSound2D(this, Sound, 0.5f, 1.f, 0.f, nullptr, false, false);
	if (FootstepAudio)
	{
		FootstepAudio->Stop();
	}
}

void AGSD2_ProjectPlayerController::UpdateFootsteps()
{
	if (!FootstepAudio) return;

	// 땅 위에서 일정 속도 이상으로 움직이는 중인지
	const APawn* MyPawn = GetPawn();
	const UPawnMovementComponent* Movement = MyPawn ? MyPawn->GetMovementComponent() : nullptr;
	const bool bWalking = Movement && Movement->IsMovingOnGround() && MyPawn->GetVelocity().Size2D() > 50.f && !IsMoveInputIgnored();

	if (bWalking && !FootstepAudio->IsPlaying())
	{
		FootstepAudio->Play();
	}
	else if (!bWalking && FootstepAudio->IsPlaying())
	{
		FootstepAudio->Stop();
	}
}

void AGSD2_ProjectPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// 조사 화면 조작 (04강 키 입력 바인딩). 다른 입력을 막지 않도록 bConsumeInput = false
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AGSD2_ProjectPlayerController::OnInspectClick).bConsumeInput = false;
		InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &AGSD2_ProjectPlayerController::OnInspectRelease).bConsumeInput = false;
		// ESC: 조사 화면/인벤토리 닫기 또는 일시정지 (에디터에서는 ESC 가 플레이 종료라서 P 도 같이)
		FInputKeyBinding& EscBinding = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AGSD2_ProjectPlayerController::OnEscapePressed);
		EscBinding.bConsumeInput = false;
		EscBinding.bExecuteWhenPaused = true;
		FInputKeyBinding& PauseBinding = InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AGSD2_ProjectPlayerController::TogglePause);
		PauseBinding.bConsumeInput = false;
		PauseBinding.bExecuteWhenPaused = true;
		InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AGSD2_ProjectPlayerController::OnInspectExit).bConsumeInput = false;

		// 인벤토리 (기획서 조작법: E)
		InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AGSD2_ProjectPlayerController::ToggleInventory).bConsumeInput = false;

		// 무전기 힌트(Q)는 준하 님 캐릭터 블루프린트가 처리하고, 여기서는 무전기 소리만 (입력을 막지 않음)
		InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &AGSD2_ProjectPlayerController::OnRadioKey).bConsumeInput = false;
	}

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
	
}

bool AGSD2_ProjectPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AGSD2_ProjectPlayerController::StartInspection(AInspectStation* Station)
{
	if (!Station || CurrentStation) return;

	CurrentStation = Station;

	// 오브젝트의 카메라로 시점 전환 + 이동/시점 회전 막기 + 마우스 커서 표시
	SetViewTargetWithBlend(Station, Station->BlendTime);
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	bShowMouseCursor = true;

	// 조사 카메라에 내 캐릭터 몸이 가리지 않도록 잠시 숨김
	if (APawn* MyPawn = GetPawn())
	{
		MyPawn->SetActorHiddenInGame(true);
	}

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	Station->OnInspectStart();
}

void AGSD2_ProjectPlayerController::EndInspection()
{
	AInspectStation* Station = CurrentStation;
	if (!Station) return;

	CurrentStation = nullptr;

	// 1인칭 시점으로 복귀
	SetViewTargetWithBlend(GetPawn(), Station->BlendTime);
	ResetIgnoreMoveInput();
	ResetIgnoreLookInput();
	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());

	if (APawn* MyPawn = GetPawn())
	{
		MyPawn->SetActorHiddenInGame(false);
	}

	Station->OnInspectEnd();
}

void AGSD2_ProjectPlayerController::OnInspectClick()
{
	if (!CurrentStation) return;

	// 누른 순간을 먼저 알려준다 (물건 끌기 시작 등)
	CurrentStation->HandleInspectPress();
	if (!CurrentStation) return; // 누르자마자 조사가 끝났을 수도 있음

	// 마우스 커서 위치로 라인 트레이스 (05강) 해서 맞은 물체를 조사 오브젝트에 전달
	FHitResult Hit;
	if (GetHitResultUnderCursor(ECC_Visibility, false, Hit))
	{
		CurrentStation->HandleInspectClick(Hit);
	}
}

void AGSD2_ProjectPlayerController::UpdateHUDVisibility(float DeltaTime)
{
	// 조사 화면, 대사·연출 중(이동이 막혀 있을 때), 다른 화면(커서가 보일 때)에는 조준점/안내 문구/목표를 숨긴다
	const bool bHideHUD = IsInspecting() || IsMoveInputIgnored() || bShowMouseCursor;
	HUDWidget->SetVisibility(bHideHUD ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);

	// 현재 목표 위젯은 캐릭터 블루프린트(준하 님)가 만들기 때문에, 1초마다 화면에서 찾아 둔다
	if (!ObjectiveWidget.IsValid())
	{
		ObjectiveSearchTime -= DeltaTime;
		if (ObjectiveSearchTime > 0.f) return;
		ObjectiveSearchTime = 1.f;

		TArray<UUserWidget*> Found;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Found, UUserWidget::StaticClass(), true);
		for (UUserWidget* Widget : Found)
		{
			if (Widget && Widget->GetClass()->GetName().StartsWith(TEXT("WBP_Objective")))
			{
				ObjectiveWidget = Widget;
				break;
			}
		}
		if (!ObjectiveWidget.IsValid()) return;
	}

	// 블루프린트가 정하는 Visibility 는 건드리지 않고 투명도만 바꾼다
	ObjectiveWidget->SetRenderOpacity(bHideHUD ? 0.f : 1.f);
}

void AGSD2_ProjectPlayerController::OnEscapePressed()
{
	if (!PauseWidget && (InventoryWidget || CurrentStation))
	{
		OnInspectExit();
		return;
	}
	TogglePause();
}

void AGSD2_ProjectPlayerController::TogglePause()
{
	// 닫기
	if (PauseWidget)
	{
		PauseWidget->RemoveFromParent();
		PauseWidget = nullptr;
		SetPause(false);
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
		return;
	}

	// 다른 화면(메뉴, 선택지, 조사 화면, 인벤토리 등)이 떠 있을 때는 열지 않는다
	if (bShowMouseCursor || IsInspecting() || InventoryWidget) return;

	// 열기 (08강: 위젯 만들기 → 화면에 추가 → 마우스 커서 표시 + 게임 멈춤)
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));
	PauseWidget = CreateWidget<UPauseWidget>(this, UPauseWidget::StaticClass());
	PauseWidget->Setup(this);
	PauseWidget->AddToViewport(20);

	SetPause(true);
	bShowMouseCursor = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
}

void AGSD2_ProjectPlayerController::SetMasterVolume(float Volume)
{
	MasterVolume = FMath::Clamp(Volume, 0.f, 1.f);

	// 게임 전체 소리 크기 (오디오 장치의 전체 볼륨)
	if (UWorld* World = GetWorld())
	{
		if (FAudioDeviceHandle AudioDevice = World->GetAudioDevice())
		{
			AudioDevice->SetTransientPrimaryVolume(MasterVolume);
		}
	}
}

void AGSD2_ProjectPlayerController::OnInspectRelease()
{
	if (CurrentStation)
	{
		CurrentStation->HandleInspectRelease();
	}
}

void AGSD2_ProjectPlayerController::OnInspectExit()
{
	if (InventoryWidget)
	{
		ToggleInventory();
	}
	else if (CurrentStation)
	{
		EndInspection();
	}
}

void AGSD2_ProjectPlayerController::ToggleInventory()
{
	// 닫기
	if (InventoryWidget)
	{
		UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));
		InventoryWidget->RemoveFromParent();
		InventoryWidget = nullptr;

		ResetIgnoreMoveInput();
		ResetIgnoreLookInput();
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
		return;
	}

	// 조사 화면이나 대사 중(이동이 막혀 있을 때)에는 열지 않는다
	if (IsInspecting() || IsMoveInputIgnored()) return;

	UInventoryComponent* Inventory = GetPawn() ? GetPawn()->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory) return;

	// 열기 (08강: 위젯 만들기 → 화면에 추가 → 마우스 커서 표시)
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_UI_Click"));
	InventoryWidget = CreateWidget<UInventoryWidget>(this, UInventoryWidget::StaticClass());
	InventoryWidget->Setup(Inventory);
	InventoryWidget->AddToViewport(5);

	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
}

void AGSD2_ProjectPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// 1인칭 템플릿 캐릭터는 전신 모델(GetMesh)과 1인칭 팔 모델이 따로 있다.
	// 전신 모델은 "주인에게는 안 보임"이라 평소엔 안 보이지만, 거울 반사나 조사 카메라·연출 카메라에서는 보여서
	// 거울에 기본 언리얼 캐릭터가 비치거나 배수구 조사 화면을 가렸다 → 게임에서는 숨기고 그림자도 끈다
	const ACharacter* MyCharacter = Cast<ACharacter>(InPawn);
	USkeletalMeshComponent* Body = MyCharacter ? MyCharacter->GetMesh() : nullptr;
	if (!Body) return;

	TArray<USkeletalMeshComponent*> Meshes;
	MyCharacter->GetComponents<USkeletalMeshComponent>(Meshes);
	if (Meshes.Num() > 1)   // 팔 모델이 따로 있을 때만 (팔까지 사라지지 않게)
	{
		Body->SetHiddenInGame(true);   // 자식(팔 모델)에는 전파하지 않음
		Body->SetCastShadow(false);
	}
}

void AGSD2_ProjectPlayerController::OnRadioKey()
{
	// 무전기를 받은 뒤(로비) 또는 방탈출 맵에서만. 대사·조사 화면 중에는 소리 내지 않는다
	const bool bHasRadio = UGSD2FunctionLibrary::HasProgressFlag(this, TEXT("RadioGiven"))
		|| GetWorld()->GetMapName().Contains(TEXT("Integration"));
	if (!bHasRadio || IsInspecting() || IsMoveInputIgnored()) return;

	// 보관함을 연 뒤부터는 직원이 응답하지 않는다 → 지지직 잡음
	const UGSD2GameInstance* GameInstance = Cast<UGSD2GameInstance>(GetGameInstance());
	const bool bNoAnswer = (GameInstance && GameInstance->IsRadioNoiseOnly())
		|| UGSD2FunctionLibrary::HasProgressFlag(this, TEXT("PhoneBoxOpened"));
	bRadioNoAnswer = bNoAnswer;

	// 무전기 켜지는 소리(딸깍 + 짧은 잡음)를 먼저 내고, 0.35초 뒤에 응답 소리 (06강 타이머)
	// 연타해도 소리가 겹치지 않도록 응답 대기 중에는 무시
	if (GetWorldTimerManager().IsTimerActive(RadioReplyTimer)) return;
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_RadioOn"));
	GetWorldTimerManager().SetTimer(RadioReplyTimer, this, &AGSD2_ProjectPlayerController::PlayRadioReply, 0.35f, false);
}

void AGSD2_ProjectPlayerController::PlayRadioReply()
{
	UGSD2FunctionLibrary::PlaySFX(this, bRadioNoAnswer ? TEXT("S_RadioStaticShort") : TEXT("S_RadioBeep"));
}
