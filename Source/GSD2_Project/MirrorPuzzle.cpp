#include "MirrorPuzzle.h"
#include "GSD2FunctionLibrary.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

// ---------------- AFoggedMirror ----------------

AFoggedMirror::AFoggedMirror()
{
	// 기본 모양: 엔진 기본 큐브로 만든 폭 100, 높이 120, 두께 2 판 (앞면이 +X 방향)
	MirrorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MirrorMesh"));
	MirrorMesh->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		MirrorMesh->SetStaticMesh(CubeMesh.Object);
	}
	MirrorMesh->SetRelativeScale3D(FVector(0.02f, 1.f, 1.2f));

	CodeText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("CodeText"));
	CodeText->SetupAttachment(Root);
	CodeText->SetRelativeLocation(FVector(2.f, 0.f, 0.f));
	CodeText->SetHorizontalAlignment(EHTA_Center);
	CodeText->SetVerticalAlignment(EVRTA_TextCenter);
	CodeText->SetWorldSize(40.f);
	CodeText->SetTextRenderColor(FColor(230, 240, 255));
	CodeText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CodeText->SetHiddenInGame(true);

	// 조사 범위는 거울 앞면, 조사 화면은 거울 정면에서 확대
	InteractBox->SetBoxExtent(FVector(10.f, 50.f, 60.f));
	InteractBox->SetRelativeLocation(FVector(10.f, 0.f, 0.f));
	InspectCamera->SetRelativeLocation(FVector(90.f, 0.f, 0.f));
	InspectCamera->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));

	PromptText = FText::FromString(TEXT("거울 조사하기"));
}

void AFoggedMirror::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	CodeText->SetText(FText::FromString(Code));
}

void AFoggedMirror::BeginPlay()
{
	Super::BeginPlay();

	// 맵의 숫자·김 모델을 이름으로 찾아서 처음에는 숨긴다
	if (RevealActorNames.Num() == 0) return;
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(this, AActor::StaticClass(), FoundActors);
	for (AActor* Actor : FoundActors)
	{
		if (Actor && RevealActorNames.Contains(Actor->GetFName()))
		{
			Actor->SetActorHiddenInGame(true);
			RevealActors.Add(Actor);
		}
	}
}

void AFoggedMirror::Reveal()
{
	if (bRevealed || GetWorldTimerManager().IsTimerActive(RevealTimer)) return;

	// 김이 서리는 시간만큼 기다렸다가 숫자 표시 (06강 타이머)
	GetWorldTimerManager().SetTimer(RevealTimer, this, &AFoggedMirror::FinishReveal, FMath::Max(RevealDelay, 0.01f), false);
}

void AFoggedMirror::FinishReveal()
{
	bRevealed = true;

	if (FoggedMaterial)
	{
		MirrorMesh->SetMaterial(0, FoggedMaterial);
	}
	if (RevealActors.Num() > 0)
	{
		// 맵의 숫자·김 모델을 보여준다
		for (AActor* Actor : RevealActors)
		{
			if (Actor) Actor->SetActorHiddenInGame(false);
		}
	}
	else
	{
		CodeText->SetText(FText::FromString(Code));
		CodeText->SetHiddenInGame(false);
	}

	UGSD2FunctionLibrary::ShowMonologue(this, RevealMessage);
}

// ---------------- AFaucet ----------------

AFaucet::AFaucet()
{
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 기본 모양: 엔진 기본 원기둥으로 만든 지름 30, 높이 50 (수도꼭지 대용). 바닥이 액터 위치에 오도록 올림
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
	Mesh->SetRelativeScale3D(FVector(0.3f, 0.3f, 0.5f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 25.f));

	PromptText = FText::FromString(TEXT("수도꼭지 틀기"));

	// 수증기: 엔진 기본 평면(100x100cm) + 내가 만든 수증기 재질
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneFinder.Succeeded())
	{
		PlaneMesh = PlaneFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SteamFinder(TEXT("/Game/Yonggyu/FX/M_Steam.M_Steam"));
	if (SteamFinder.Succeeded())
	{
		SteamMaterial = SteamFinder.Object;
	}

	// 수증기를 움직이는 동안만 Tick (처음엔 꺼 둠)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void AFaucet::BeginPlay()
{
	Super::BeginPlay();

	// 수증기 액터를 이름으로 찾아 두고, 물을 틀기 전에는 숨긴다
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(this, AActor::StaticClass(), FoundActors);
	for (AActor* Actor : FoundActors)
	{
		if (Actor && SteamActorNames.Contains(Actor->GetFName()))
		{
			SteamActors.Add(Actor);
		}
	}
	SetSteamVisible(false);

	CreateSteamPuffs();
}

void AFaucet::CreateSteamPuffs()
{
	if (!PlaneMesh || !SteamMaterial) return;

	for (int32 i = 0; i < SteamPuffCount; ++i)
	{
		// 실행 중에 컴포넌트 만들기: NewObject → 설정 → RegisterComponent
		UStaticMeshComponent* Puff = NewObject<UStaticMeshComponent>(this);
		Puff->SetStaticMesh(PlaneMesh);
		Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Puff->SetCastShadow(false);
		// 월드 좌표로 직접 움직이므로 부모(액터)의 위치·크기를 따르지 않게
		Puff->SetUsingAbsoluteLocation(true);
		Puff->SetUsingAbsoluteRotation(true);
		Puff->SetUsingAbsoluteScale(true);
		Puff->SetupAttachment(RootComponent);
		Puff->RegisterComponent();
		Puff->SetVisibility(false);

		// 판마다 진하기를 따로 바꿀 수 있게 재질 인스턴스를 따로 만든다
		SteamMIDs.Add(Puff->CreateDynamicMaterialInstance(0, SteamMaterial));
		SteamPuffs.Add(Puff);
		PuffAge.Add(-1.f); // -1 = 쉬는 중
		PuffStart.Add(FVector::ZeroVector);
		PuffDrift.Add(FVector::ZeroVector);
	}
}

void AFaucet::StartPuff(int32 Index)
{
	const FVector Origin = SteamOrigin.IsZero() ? Mesh->GetComponentLocation() : SteamOrigin;
	// 시작 위치와 흘러가는 방향을 조금씩 다르게 (06강 랜덤)
	PuffStart[Index] = Origin + FVector(FMath::FRandRange(-SteamSpread, SteamSpread), FMath::FRandRange(-SteamSpread, SteamSpread), 0.f);
	PuffDrift[Index] = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f) * SteamSpread;
	PuffAge[Index] = 0.f;
	SteamPuffs[Index]->SetVisibility(true);
}

void AFaucet::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 1) 물이 틀어져 있으면 일정한 간격으로 쉬고 있는 판을 하나씩 출발시킨다
	if (bSteamOn && SteamPuffs.Num() > 0)
	{
		SteamSpawnTimer -= DeltaTime;
		if (SteamSpawnTimer <= 0.f)
		{
			SteamSpawnTimer = SteamLifetime / SteamPuffs.Num();
			const int32 Free = PuffAge.IndexOfByPredicate([](float Age) { return Age < 0.f; });
			if (Free != INDEX_NONE)
			{
				StartPuff(Free);
			}
		}
	}

	// 2) 떠 있는 판들: 위로 올라가며 커지고, 처음엔 진해졌다가 점점 흐려진다. 항상 카메라를 바라본다
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const FVector CameraLocation = (PC && PC->PlayerCameraManager) ? PC->PlayerCameraManager->GetCameraLocation() : GetActorLocation();
	bool bAnyActive = false;

	for (int32 i = 0; i < SteamPuffs.Num(); ++i)
	{
		if (PuffAge[i] < 0.f) continue;

		PuffAge[i] += DeltaTime;
		const float T = PuffAge[i] / SteamLifetime; // 0 → 1
		if (T >= 1.f)
		{
			PuffAge[i] = -1.f;
			SteamPuffs[i]->SetVisibility(false);
			continue;
		}
		bAnyActive = true;

		const FVector Location = PuffStart[i] + PuffDrift[i] * T + FVector(0.f, 0.f, SteamRiseSpeed * PuffAge[i]);
		const float Size = FMath::Lerp(SteamStartSize, SteamEndSize, FMath::Sqrt(T)); // 처음에 빨리 커지고 천천히
		const float Fade = (T < 0.2f) ? (T / 0.2f) : (1.f - T) / 0.8f;           // 0→1→0

		SteamPuffs[i]->SetWorldLocation(Location);
		// 평면은 위(+Z)를 보고 있으므로, Z 축을 카메라 쪽으로 돌리면 판이 카메라를 정면으로 본다
		SteamPuffs[i]->SetWorldRotation(FRotationMatrix::MakeFromZ(CameraLocation - Location).Rotator());
		SteamPuffs[i]->SetWorldScale3D(FVector(Size / 100.f));
		if (SteamMIDs[i])
		{
			SteamMIDs[i]->SetScalarParameterValue(TEXT("Opacity"), SteamMaxOpacity * Fade);
		}
	}

	// 3) 물을 잠갔고 남은 판도 다 사라지면 Tick 을 끈다 (안 쓸 때는 비용 0)
	if (!bSteamOn && !bAnyActive)
	{
		SetActorTickEnabled(false);
	}
}

void AFaucet::SetSteamVisible(bool bVisible)
{
	for (AActor* Steam : SteamActors)
	{
		if (Steam)
		{
			Steam->SetActorHiddenInGame(!bVisible);
		}
	}
}

void AFaucet::Interact_Implementation(AActor* Interactor)
{
	// 배수구 조사 전에는 반응하지 않는다
	if (!UGSD2FunctionLibrary::HasProgressFlag(this, RequiredFlag)) return;

	// 손잡이 돌리는 소리
	UGSD2FunctionLibrary::PlaySFX(this, TEXT("S_Faucet"), this);

	if (bTurnedOn)
	{
		// 켜져 있으면 잠근다: 물소리를 서서히 끈다 (14강 FadeOut)
		bTurnedOn = false;
		SetSteamVisible(false);
		bSteamOn = false; // 떠 있던 수증기는 자연스럽게 사라지게 둔다
		if (WaterAudio)
		{
			WaterAudio->FadeOut(0.5f, 0.f);
			WaterAudio = nullptr;
		}
		UGSD2FunctionLibrary::ShowMonologue(this, TurnOffMessage);
		return;
	}

	bTurnedOn = true;
	SetSteamVisible(true);
	bSteamOn = true;
	SteamSpawnTimer = 0.f;
	SetActorTickEnabled(true);

	// 물 흐르는 소리(수도꼭지 위치에서 3D). 12/13: 반복하지 않고 한 번만 (S_TapWater 에셋의 Looping 을 끔)
	if (USoundBase* Water = UGSD2FunctionLibrary::LoadSound(TEXT("S_TapWater")))
	{
		WaterAudio = UGameplayStatics::SpawnSoundAttached(Water, Mesh);
	}

	// 거울에 김이 서리는 연출은 처음 틀 때 한 번만
	if (bMirrorRevealed)
	{
		UGSD2FunctionLibrary::ShowMonologue(this, TurnOnAgainMessage);
		return;
	}
	bMirrorRevealed = true;

	UGSD2FunctionLibrary::SetProgressFlag(this, TurnOnFlag);
	UGSD2FunctionLibrary::ShowMonologue(this, TurnOnMessage);

	if (Mirror)
	{
		Mirror->Reveal();
	}
}

FText AFaucet::GetPromptText() const
{
	// 조건을 만족하기 전에는 안내 문구를 띄우지 않는다
	if (!UGSD2FunctionLibrary::HasProgressFlag(this, RequiredFlag)) return FText::GetEmpty();
	return bTurnedOn ? TurnOffPromptText : PromptText;
}
