// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GuideWidget.h"
#include "GSD2_ProjectPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class UGameHUDWidget;
class AInspectStation;
class UInventoryWidget;

/**
 *  Simple first person Player Controller
 *  Manages the input mapping context.
 *  Overrides the Player Camera Manager class.
 */
UCLASS(abstract, config="Game")
class GSD2_PROJECT_API AGSD2_ProjectPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	AGSD2_ProjectPlayerController();

	/** 조사 시점 시작: 해당 오브젝트 카메라로 전환하고 마우스 커서 표시 */
	void StartInspection(AInspectStation* Station);

	/** 조사 시점 종료: 1인칭 시점으로 복귀 */
	void EndInspection();

	/** 조사 화면이 열려 있는지 */
	bool IsInspecting() const { return CurrentStation != nullptr; }

	/** E 키: 인벤토리 화면 열기 / 닫기 */
	void ToggleInventory();

	/** 짧은 독백을 대사창에 띄우고 Duration 초 뒤에 닫는다 (자물쇠, 퍼즐 결과 등) */
	void ShowSubtitle(const FText& Speaker, const FText& Text, float Duration);

	/** 조작 안내를 순서대로 화면 위쪽에 띄운다. 각 안내는 해당 키를 누르면(조작을 익히면) 사라진다 */
	void ShowTutorials(const TArray<FTutorialStep>& Steps);

	/** 아이템 획득 같은 짧은 알림 (Duration 초 뒤에 사라짐) */
	void ShowNotice(const FText& Text, float Duration = 2.5f);

	/** 화면을 Time 초 동안 From → To 진하기로 검게 바꾼다 (1 = 완전히 검음, Time 0 = 바로) */
	void FadeScreen(float FromAlpha, float ToAlpha, float Time);

	/** 배경음악 / 환경음 (반복 재생, 서서히 커지고 작아짐) */
	void PlayBGM(class USoundBase* Sound, float Volume);
	void StopBGM();
	void PlayAmbient(class USoundBase* Sound, float Volume);
	void StopAmbient();

	/** 걸을 때 나는 발소리 바꾸기 */
	void SetFootstepSound(class USoundBase* Sound);

	/** ESC(에디터에서는 P): 일시정지 화면 열기 / 닫기 */
	void TogglePause();

	/** 전체 볼륨 바꾸기 (0~1) */
	void SetMasterVolume(float Volume);

	/** 설정 값: 레벨이 바뀌어도 유지되도록 static (게임을 껐다 켜면 기본값) */
	static float MasterVolume;
	static float MouseSensitivity;

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** 게임 화면 HUD 위젯 블루프린트 (WBP_HUD) - 블루프린트 플레이어 컨트롤러에서 지정 */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UGameHUDWidget> BP_HUDWidget;

	/** 화면에 추가된 HUD 위젯 */
	UPROPERTY()
	TObjectPtr<UGameHUDWidget> HUDWidget;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** 매 프레임: 조준 중인 상호작용 대상을 HUD 에 표시 */
	virtual void PlayerTick(float DeltaTime) override;

	/** 조사 화면에서 마우스 왼쪽 클릭 */
	void OnInspectClick();

	/** 조사 화면에서 마우스 왼쪽 버튼을 뗌 (물건 끌기 끝) */
	void OnInspectRelease();

	/** 조사 화면에서 ESC / 마우스 오른쪽 */
	void OnInspectExit();

	/** ESC: 조사 화면/인벤토리가 열려 있으면 닫고, 아니면 일시정지 */
	void OnEscapePressed();

	/** 일시정지 화면 */
	UPROPERTY()
	TObjectPtr<class UPauseWidget> PauseWidget;

	/** 캐릭터 블루프린트가 만든 현재 목표 위젯 (WBP_Objective). 대사·연출 중에는 투명하게 */
	TWeakObjectPtr<UUserWidget> ObjectiveWidget;
	float ObjectiveSearchTime = 0.f;

	/** HUD 와 목표 위젯 보이기 / 숨기기 */
	void UpdateHUDVisibility(float DeltaTime);

	/** 조작 안내 / 획득 알림 화면 */
	UPROPERTY()
	TObjectPtr<UGuideWidget> GuideWidget;

	UGuideWidget* GetGuide();

	/** 아직 보여주지 않은 조작 안내 (앞에서부터 하나씩) */
	TArray<FTutorialStep> TutorialQueue;
	bool bTutorialShowing = false;
	float TutorialElapsed = 0.f;

	FTimerHandle TutorialNextTimer;
	FTimerHandle NoticeTimer;

	/** 서서히 어두워지기/밝아지기 진행 상태 */
	float FadeFrom = 0.f;
	float FadeTo = 0.f;
	float FadeDuration = 0.f;
	float FadeStartTime = 0.f;
	FTimerHandle FadeTimer;
	void UpdateFade();

	/** 반복 재생 중인 소리 */
	UPROPERTY()
	TObjectPtr<class UAudioComponent> BGMAudio;

	UPROPERTY()
	TObjectPtr<class UAudioComponent> AmbientAudio;

	UPROPERTY()
	TObjectPtr<class UAudioComponent> FootstepAudio;

	/** 움직이고 있으면 발소리 재생, 멈추면 끔 */
	void UpdateFootsteps();

	/** 준하님 조사 화면(BP_InspectItem) 열림/닫힘 감지
	 *  - 열 때: 그 물건의 태그 "SFX_사운드이름" 효과음 재생 (종이 바스락, 책장 넘기기)
	 *  - 닫을 때: 태그 "After_이벤트이름" 이벤트 재생 (조사 후 공포 연출) */
	UPROPERTY()
	TObjectPtr<AActor> LastFocusActor;

	UPROPERTY()
	TObjectPtr<AActor> OpenedScreenActor;

	bool bOtherScreenOpen = false;
	TSet<FName> PlayedAfterEvents;
	void UpdateOtherScreen(AActor* FocusActor);

	/** 매 프레임 안내에 해당하는 키를 눌렀는지 검사 */
	void CheckTutorial(float DeltaTime);
	void ShowNextTutorial();
	void HideNotice();

	/** 독백용 대사창 위젯 블루프린트 (기본값: 준하 님 WBP_Dialogue) */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> SubtitleWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> SubtitleWidget;

	FTimerHandle SubtitleTimer;

	void HideSubtitle();

	/** 열려 있는 인벤토리 화면 (닫혀 있으면 nullptr) */
	UPROPERTY()
	TObjectPtr<UInventoryWidget> InventoryWidget;

	/** 지금 조사 중인 오브젝트 */
	UPROPERTY()
	TObjectPtr<AInspectStation> CurrentStation;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** 캐릭터에 빙의할 때: 1인칭 팔 모델과 따로 있는 전신 모델(기본 언리얼 캐릭터)을 숨긴다 */
	virtual void OnPossess(APawn* InPawn) override;

	/** Q(무전기 힌트)를 누르면 무전기 소리. 직원이 응답하지 않는 구간(보관함을 연 뒤)은 잡음 */
	void OnRadioKey();

	// 12/13: Q 를 누르면 무전기 켜지는 소리 → 잠깐 뒤 응답(삑 / 잡음)
	void PlayRadioReply();
	FTimerHandle RadioReplyTimer;
	bool bRadioNoAnswer = false;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;
};
