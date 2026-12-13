#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GuideWidget.h"
#include "StoryEvent.generated.h"

class ADoorBase;
class AInspectStation;
class UReservationWidget;
class UStoryWidget;
class UPhoneWidget;
class UUserWidget;
class USoundBase;
class ULightComponent;
class UAudioComponent;

// 대사 한 줄 (말하는 사람 + 내용)
USTRUCT(BlueprintType)
struct FStoryLine
{
	GENERATED_BODY()

	// 비우면 독백/효과음 설명처럼 이름 없이 표시
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	FText Speaker;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story", meta = (MultiLine = true))
	FText Text;

	// 0 이면 마우스 왼쪽 클릭으로 다음 대사 (기획서 방식), 0 보다 크면 그 시간 뒤 자동으로 넘어감
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	float Duration = 0.f;

	// 이 줄이 나올 때 재생할 효과음 (예: 무전기 잡음, 문 두드리는 소리)
	// 글씨(Text)를 비우면 대사창 없이 소리만 나오고 Duration 뒤에 다음 줄로 넘어간다
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	TObjectPtr<USoundBase> Sound;
};

// 이야기 이벤트 (메인 메뉴, 독백, 직원 대화, 범인 공개, 경찰 신고, 엔딩 등)
// - Play() 하면 대사를 한 줄씩 화면 하단에 보여주고, 마우스 왼쪽 클릭으로 넘긴다 (04강 키 바인딩)
// - 끝나면 진행 표시/목표/힌트를 바꾸고, 문 잠금 해제, 아이템 지급, 다음 이벤트 연결
// - 선택지, 엔딩 화면, 휴대폰 화면도 이 이벤트에서 띄운다
UCLASS()
class GSD2_PROJECT_API AStoryEvent : public AActor
{
	GENERATED_BODY()

public:
	AStoryEvent();

	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable, Category = "Story")
	void Play();

	// true 면 레벨이 시작될 때 자동으로 재생 (메인 메뉴, 맵 도착 독백 등)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	bool bPlayOnStart = false;

	// 위젯 버튼에서 호출
	void OnChoice(int32 Index);
	void OnEndingButton(int32 Index);
	void OnPhoneCalled();
	void OnReserved();

	// 대사 없이 선택지만 다시 보여주기 (배드 엔딩 → 선택지로 돌아가기)
	void ShowChoicesOnly();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	TArray<FStoryLine> Lines;

	// 대사가 나오는 동안 이동 막기
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	bool bLockPlayer = true;

	// 12/13: 대사 중에도 시점은 돌릴 수 있게 (화면이 고정돼 답답하다는 테스트 의견)
	// → 시점까지 막아야 하는 연출에서만 켠다
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	bool bLockLook = false;

	// 검은 화면 위에 대사 표시 (암전, 엔딩 텍스트)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	bool bBlackScreen = false;

	// 대사가 나오는 동안 이 카메라로 화면 전환 (예: 집 책상 노트북 화면), 끝나면 1인칭으로 복귀
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	TObjectPtr<AActor> ViewTarget;

	// 시작할 때 플레이어가 이 대상을 바라보게 한다 (예: 호출 벨 뒤에 나타난 직원)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	TObjectPtr<AActor> LookAtTarget;

	// 시작할 때 플레이어를 이 위치/방향으로 옮긴다 (예: 카페 건물 앞 도착 지점)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	TObjectPtr<AActor> PlayerMoveTarget;

	// 시작할 때 바로 바꿀 현재 목표 (맵에 도착하자마자 보여야 하는 목표)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	FText StartObjective;

	// bPlayOnStart 일 때 레벨 시작 후 몇 초 뒤에 재생할지
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	float StartDelay = 0.3f;

	// 0 보다 크면 시작할 때 검은 화면에서 이 시간(초) 동안 서서히 밝아진다 (기획서: 화면 전환)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Screen")
	float FadeInTime = 0.f;

	// 0 보다 크면 대사가 끝난 뒤 이 시간(초) 동안 서서히 어두워지고, 다음 단계로 넘어간다
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Screen")
	float FadeOutTime = 0.f;

	// true 면 대사창 대신 화면 하단 가운데 흰 글씨로 표시 (검은 화면 독백)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Screen")
	bool bNarration = false;

	// 대사가 나오는 동안 화면 가운데에 보여줄 카드 (예: 휴대폰 화면 "배터리 3%")
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Screen", meta = (MultiLine = true))
	FText CardText;

	// 몇 번째 대사부터 카드를 보여줄지 (0 = 처음부터)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Screen")
	int32 CardStartLine = 0;

	// ---- 끝났을 때 ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	FName FinishFlag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	FText NextObjective;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	FText NextHint;

	// true 면 이후 Q 무전기는 잡음만 (준하 님 GameInstance 기능 사용)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	bool bRadioNoiseOnly = false;

	// true 면 무전기 힌트를 다시 정상으로 (방탈출 입장 후부터 무전기 사용)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	bool bRadioNormal = false;

	// 인벤토리에 넣어줄 아이템
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	TArray<FName> GiveItems;

	// 숨길 맵 액터 이름 (예: 부서진 CCTV)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	TArray<FName> HideActorNames;

	// 인벤토리에서 뺄 아이템 (예: 로비에서 휴대폰 반납)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	TArray<FName> RemoveItems;

	// 다시 보이게 할 맵 액터 이름 (예: 호출 벨을 누르면 나타나는 직원)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	TArray<FName> ShowActorNames;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	TArray<TObjectPtr<ADoorBase>> UnlockDoors;

	// 비어 있지 않으면 끝난 뒤 이 레벨로 이동 (예: 집 → 카페 건물 앞)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	FName NextLevel;

	// 이어서 재생할 이벤트
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	TObjectPtr<AStoryEvent> NextEvent;

	// 다음 이벤트를 몇 초 뒤에 재생할지 (예: 거실을 잠시 둘러본 뒤 무전기 안내)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	float NextEventDelay = 0.f;

	// 끝난 뒤 화면 위쪽에 띄울 조작 안내 (예: "E키를 눌러 인벤토리를 열 수 있다.")
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	TArray<FTutorialStep> Tutorials;

	// 끝난 뒤 바로 들어갈 조사 화면 (예: 서랍을 열면 서랍 속 물건 치우기 화면)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Result")
	TObjectPtr<AInspectStation> StartInspect;

	// ---- 대사창 ----
	// 대사 한 줄을 보여줄 위젯 (기본값: 준하 님이 만든 WBP_Dialogue)
	// 위젯 안의 SpeakerText / LineText 글자칸에 이름과 대사를 넣는다
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|UI")
	TSubclassOf<UUserWidget> DialogueWidgetClass;

	// ---- 휴대폰 화면 ----
	// true 면 대사가 끝난 뒤 휴대폰 화면을 띄우고, 112 로 전화하면 PhoneCallEvent 재생
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Phone")
	bool bOpenPhone = false;

	// true 면 보조배터리(Battery)가 있어야 휴대폰이 켜짐
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Phone")
	bool bRequireBattery = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Phone")
	TObjectPtr<AStoryEvent> PhoneCallEvent;

	// ---- 사운드 (14강) ----
	// 시작할 때 재생할 효과음 (SoundSource 가 있으면 그 위치에서 3D 로)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	TObjectPtr<USoundBase> EventSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	TObjectPtr<AActor> SoundSource;

	// true 면 플레이어 등 뒤쪽에서 들리게 (거실 탐색 중 뒤에서 들리는 발소리)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	bool bSoundBehindPlayer = false;

	// 효과음을 몇 초 뒤에 재생할지 (예: 조사 화면을 닫고 잠시 정적 뒤 접시 깨지는 소리)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	float SoundDelay = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	float SoundVolume = 1.f;

	// 배경음악 바꾸기 / 끄기 (반복 재생 사운드)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	TObjectPtr<USoundBase> BGM;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	float BGMVolume = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	bool bStopBGM = false;

	// 환경음 바꾸기 / 끄기 (골목길 소리, 조용한 실내 소리)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	TObjectPtr<USoundBase> Ambient;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	float AmbientVolume = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	bool bStopAmbient = false;

	// 이 맵에서 걸을 때 나는 발소리 (실내 나무 바닥 / 실외 콘크리트)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	TObjectPtr<USoundBase> FootstepSound;

	// 잠깐 깜빡일 조명 액터 이름 (거실 천장 조명 등)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Sound")
	TArray<FName> FlickerLightNames;

	// ---- 예약 화면 ----
	// true 면 대사가 끝난 뒤 예약 화면을 띄우고, [예약하기] 를 누르면 ReservedEvent 재생
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Reservation")
	bool bOpenReservation = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Reservation")
	TObjectPtr<AStoryEvent> ReservedEvent;

	// ---- 선택지 ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Choice")
	FText ChoiceTextA;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Choice")
	FText ChoiceTextB;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Choice")
	TObjectPtr<AStoryEvent> ChoiceEventA;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Choice")
	TObjectPtr<AStoryEvent> ChoiceEventB;

	// ---- 엔딩 ----
	// 비어 있지 않으면 대사가 끝난 뒤 엔딩 화면 (예: BAD ENDING)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Ending")
	FText EndingTitle;

	// 있으면 [선택지로 돌아가기] 버튼 → 이 이벤트의 선택지를 다시 보여줌, 없으면 [처음부터 다시하기]
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Ending")
	TObjectPtr<AStoryEvent> RetryEvent;

	// 메인 메뉴처럼 첫 번째 버튼을 다르게 쓰고 싶을 때 (예: [새 게임] → 도입부 이벤트 재생)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Ending")
	FText FirstButtonText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Ending")
	TObjectPtr<AStoryEvent> FirstButtonEvent;

	// [처음부터 다시하기] 로 갈 레벨 (비우면 지금 레벨을 다시 시작)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Ending")
	FName RestartLevel;

private:
	void ShowNextLine();

	// 마우스 왼쪽 클릭 → 다음 대사
	void OnClickNext();
	bool bWaitingClick = false;
	bool bClickBound = false;

	// 소리만 나오는 줄의 효과음 (클릭으로 건너뛰면 소리도 같이 줄인다)
	UPROPERTY()
	TObjectPtr<UAudioComponent> BeatAudio;
	void StopBeatAudio();

	void Finish();
	void SetPlayerLocked(bool bLocked, bool bShowCursor);
	UStoryWidget* GetWidget();
	void CloseWidget();

	// 버튼 처리는 클릭이 끝난 다음 프레임에 한다 (클릭 도중 위젯을 지우지 않기 위해)
	void HandleChoice();
	void HandleEndingButton();
	int32 PendingIndex = 0;

	UPROPERTY(Transient)
	TObjectPtr<UStoryWidget> StoryWidget;

	UPROPERTY(Transient)
	TObjectPtr<UPhoneWidget> PhoneWidget;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> DialogueWidget;

	UPROPERTY(Transient)
	TObjectPtr<UReservationWidget> ReservationWidget;

	// 예약 완료 화면을 띄운 이전 이벤트 (이 이벤트가 끝나면 그 화면을 닫는다)
	UPROPERTY(Transient)
	TObjectPtr<AStoryEvent> ParentEvent;

	void HandleReserved();
	void CloseReservation();

	// 화면 서서히 어둡게 / 밝게 (PlayerController 의 페이드 화면 사용)
	void FadeScreen(float FromAlpha, float ToAlpha, float Time);
	bool bFadeInStarted = false;
	bool bFadeOutDone = false;

	void PlayNextEvent();

	// 효과음 / 조명 깜빡임
	FTimerHandle SoundTimer;
	FTimerHandle FlickerTimer;
	int32 FlickerStep = 0;
	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> FlickerLights;
	void PlayEventSound();
	void StartFlicker();
	void UpdateFlicker();

	// 대사 한 줄 표시 / 대사창 닫기
	void ShowDialogueLine(const FText& Speaker, const FText& Text);
	void CloseDialogue();

	// ViewTarget 카메라에서 1인칭 시점으로 돌아가기
	void RestoreView();

	int32 LineIndex = 0;
	FTimerHandle LineTimer;
};
