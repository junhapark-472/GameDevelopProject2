#include "DragSearchStation.h"
#include "DoorBase.h"
#include "StoryEvent.h"
#include "GSD2FunctionLibrary.h"
#include "GSD2_ProjectPlayerController.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"

ADragSearchStation::ADragSearchStation()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // 조사 중에만 Tick

	// 물건을 움직일 수 있는 범위 (충돌 없음, 범위 계산용)
	DragArea = CreateDefaultSubobject<UBoxComponent>(TEXT("DragArea"));
	DragArea->SetupAttachment(Root);
	DragArea->SetBoxExtent(FVector(15.f, 20.f, 5.f));
	DragArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	PromptText = FText::FromString(TEXT("서랍 안 살펴보기"));
}

void ADragSearchStation::BeginPlay()
{
	Super::BeginPlay();

	// 서랍(DoorBase)이 맵 액터를 붙인 다음에 처리하도록 한 프레임 뒤에 (06강 타이머)
	GetWorldTimerManager().SetTimerForNextTick(this, &ADragSearchStation::FindActors);
}

void ADragSearchStation::FindActors()
{
	// 서랍에 붙어서 같이 움직이기 (13·14강 AttachToComponent)
	if (FollowDoor && FollowDoor->DoorMesh)
	{
		AttachToComponent(FollowDoor->DoorMesh, FAttachmentTransformRules::KeepWorldTransform);
	}

	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(this, AActor::StaticClass(), FoundActors);
	for (AActor* Actor : FoundActors)
	{
		if (!Actor || !Actor->GetRootComponent()) continue;

		const FName ActorName = Actor->GetFName();
		const bool bDraggable = DraggableActorNames.Contains(ActorName);
		const bool bTarget = TargetActorNames.Contains(ActorName);
		if (!bDraggable && !bTarget) continue;

		// 맵에 고정(Static)으로 놓인 액터는 움직일 수 있게 바꾼다
		Actor->GetRootComponent()->SetMobility(EComponentMobility::Movable);

		// 시작 위치 옮기기
		if (const FVector* Move = StartMoves.Find(ActorName))
		{
			Actor->AddActorWorldOffset(*Move);
		}

		if (bDraggable) Draggables.Add(Actor);
		if (bTarget) Targets.Add(Actor);
	}
}

bool ADragSearchStation::CanInspect() const
{
	if (bFound) return false;
	if (!UGSD2FunctionLibrary::HasProgressFlag(this, RequiredFlag)) return false;
	if (!DoneFlag.IsNone() && UGSD2FunctionLibrary::HasProgressFlag(this, DoneFlag)) return false;
	return true;
}

void ADragSearchStation::OnInspectStart()
{
	Super::OnInspectStart();
	SetActorTickEnabled(true);

	// 처음 한 번 드래그 조작 안내 (기획서 4-③)
	if (!bTutorialShown && !DragTutorial.Text.IsEmpty())
	{
		bTutorialShown = true;
		if (AGSD2_ProjectPlayerController* PC = Cast<AGSD2_ProjectPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
		{
			PC->ShowTutorials({ DragTutorial });
		}
	}
}

void ADragSearchStation::OnInspectEnd()
{
	Super::OnInspectEnd();
	Grabbed = nullptr;
	if (DragAudio)
	{
		DragAudio->Stop();
	}
	SetActorTickEnabled(false);
}

bool ADragSearchStation::TraceUnderCursor(FHitResult& OutHit) const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	FVector Start, Direction;
	if (!PC || !PC->DeprojectMousePositionToWorld(Start, Direction)) return false;

	// 서랍 속 물건은 상호작용 레이(Visibility)를 무시하도록 되어 있어서,
	// 채널 대신 "물체 종류"로 검사한다 (모든 물체 중 처음 맞은 것 = 가장 위에 있는 물건)
	FCollisionQueryParams Params;
	Params.bTraceComplex = true;
	Params.AddIgnoredActor(this);
	Params.AddIgnoredActor(PC->GetPawn());

	const FVector End = Start + Direction * 500.f;
	return GetWorld()->LineTraceSingleByObjectType(OutHit, Start, End, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), Params);
}

bool ADragSearchStation::GetCursorPointOnPlane(float PlaneZ, FVector& OutPoint) const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	FVector Start, Direction;
	if (!PC || !PC->DeprojectMousePositionToWorld(Start, Direction)) return false;
	if (FMath::IsNearlyZero(Direction.Z)) return false;

	// 마우스 방향의 직선이 높이 PlaneZ 에 닿는 지점
	const float Distance = (PlaneZ - Start.Z) / Direction.Z;
	if (Distance <= 0.f) return false;

	OutPoint = Start + Direction * Distance;
	return true;
}

void ADragSearchStation::HandleInspectPress()
{
	FHitResult Hit;
	if (!TraceUnderCursor(Hit)) return;
	AActor* HitActor = Hit.GetActor();
	if (!HitActor) return;

	// 목표 물건을 클릭하면 획득
	if (Targets.Contains(HitActor))
	{
		bFound = true;
		Grabbed = nullptr;
		if (AGSD2_ProjectPlayerController* PC = Cast<AGSD2_ProjectPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
		{
			PC->EndInspection();
		}
		if (FoundEvent)
		{
			FoundEvent->Play();
		}
		return;
	}

	// 치울 수 있는 물건이면 끌기 시작
	// (맵 모델의 기준점이 물건 위치와 다를 수 있어서, 눈에 보이는 중심(Bounds)을 기준으로 움직인다)
	if (Draggables.Contains(HitActor))
	{
		FVector Center, Extent;
		HitActor->GetActorBounds(false, Center, Extent);

		Grabbed = HitActor;
		GrabPlaneZ = Hit.ImpactPoint.Z;

		// 잡동사니 뒤적이는 소리 (끄는 동안만)
		if (!DragAudio)
		{
			DragAudio = UGameplayStatics::SpawnSound2D(this, UGSD2FunctionLibrary::LoadSound(TEXT("S_Rummage")), 0.8f, 1.f, 0.f, nullptr, false, false);
		}
		else
		{
			DragAudio->Play();
		}
		GrabOffset = Center - Hit.ImpactPoint;
		PivotToCenter = Center - HitActor->GetActorLocation();
	}
}

void ADragSearchStation::HandleInspectRelease()
{
	Grabbed = nullptr;
	if (DragAudio)
	{
		DragAudio->Stop();
	}
}

void ADragSearchStation::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Grabbed) return;

	// 잡은 높이의 평면 위에서 마우스가 가리키는 점
	FVector CursorPoint;
	if (!GetCursorPointOnPlane(GrabPlaneZ, CursorPoint)) return;

	// 물건 중심이 갈 곳을 범위 상자 기준 좌표로 바꿔서 가로/세로만 범위 안으로 제한
	const FTransform AreaTransform = DragArea->GetComponentTransform();
	const FVector Extent = DragArea->GetUnscaledBoxExtent();
	FVector Local = AreaTransform.InverseTransformPosition(CursorPoint + GrabOffset);
	Local.X = FMath::Clamp(Local.X, -Extent.X, Extent.X);
	Local.Y = FMath::Clamp(Local.Y, -Extent.Y, Extent.Y);
	const FVector NewCenter = AreaTransform.TransformPosition(Local);

	// 중심 → 기준점으로 되돌리고, 높이는 그대로 둔다
	FVector NewLocation = NewCenter - PivotToCenter;
	NewLocation.Z = Grabbed->GetActorLocation().Z;
	Grabbed->SetActorLocation(NewLocation);
}
