#include "DragSearchStation.h"
#include "DoorBase.h"
#include "StoryEvent.h"
#include "GSD2FunctionLibrary.h"
#include "GSD2_ProjectPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/ShapeComponent.h"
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

	// 1) 이름이 적힌 맵 액터 모으기
	TMap<FName, AActor*> ByName;
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(this, AActor::StaticClass(), FoundActors);
	for (AActor* Actor : FoundActors)
	{
		if (!Actor || !Actor->GetRootComponent()) continue;

		const FName ActorName = Actor->GetFName();
		const bool bListed = DraggableActorNames.Contains(ActorName) || TargetActorNames.Contains(ActorName)
			|| StartMoves.Contains(ActorName) || AttachToActorNames.Contains(ActorName);
		if (!bListed) continue;

		// 맵에 고정(Static)으로 놓인 액터는 움직일 수 있게 바꾼다
		Actor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		ByName.Add(ActorName, Actor);
	}
	// 부모 쪽 이름도 움직일 수 있게
	for (const TPair<FName, FName>& Pair : AttachToActorNames)
	{
		if (!ByName.Contains(Pair.Value))
		{
			for (AActor* Actor : FoundActors)
			{
				if (Actor && Actor->GetFName() == Pair.Value && Actor->GetRootComponent())
				{
					Actor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
					ByName.Add(Pair.Value, Actor);
					break;
				}
			}
		}
	}

	// 2) 한 덩어리로 묶기 (휴대폰·이름표를 지퍼백에 붙임)
	for (const TPair<FName, FName>& Pair : AttachToActorNames)
	{
		AActor* Child = ByName.FindRef(Pair.Key);
		AActor* Parent = ByName.FindRef(Pair.Value);
		if (Child && Parent)
		{
			Child->AttachToActor(Parent, FAttachmentTransformRules::KeepWorldTransform);
		}
	}

	// 3) 시작 위치 옮기기 (부모를 옮기면 붙은 물건도 같이 움직인다)
	for (const TPair<FName, FVector>& Pair : StartMoves)
	{
		if (AActor* Actor = ByName.FindRef(Pair.Key))
		{
			Actor->AddActorWorldOffset(Pair.Value);
		}
	}

	// 4) 끌 수 있는 물건 / 목표 물건 목록
	for (const FName& Name : DraggableActorNames)
	{
		if (AActor* Actor = ByName.FindRef(Name)) Draggables.Add(Actor);
	}
	for (const FName& Name : TargetActorNames)
	{
		if (AActor* Actor = ByName.FindRef(Name)) Targets.Add(Actor);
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
	DropGrabbed();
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

	// 맞은 것들을 모두 받아서, 눈에 보이지 않는 상자(조사 범위, 이야기 트리거)는 건너뛰고
	// 처음 맞은 "모델"을 고른다
	const FVector End = Start + Direction * 500.f;
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Start, End, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), Params);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });
	for (const FHitResult& Hit : Hits)
	{
		if (Hit.GetComponent() && Hit.GetComponent()->IsA<UShapeComponent>()) continue;
		OutHit = Hit;
		return true;
	}
	return false;
}

AActor* ADragSearchStation::FindListedActor(AActor* HitActor) const
{
	// 맞은 액터부터 붙어 있는 부모 쪽으로 올라가며 목록에 있는 물건을 찾는다
	for (AActor* Actor = HitActor; Actor; Actor = Actor->GetAttachParentActor())
	{
		if (Targets.Contains(Actor) || Draggables.Contains(Actor)) return Actor;
	}
	return nullptr;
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
	AActor* HitActor = FindListedActor(Hit.GetActor());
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
			DragAudio = UGameplayStatics::SpawnSound2D(this, UGSD2FunctionLibrary::LoadSound(DragSoundName), 0.8f, 1.f, 0.f, nullptr, false, false);
		}
		else
		{
			DragAudio->Play();
		}
		GrabOffset = Center - Hit.ImpactPoint;
		PivotToCenter = Center - HitActor->GetActorLocation();

		// 다른 물건 위로 지나갈 수 있게 살짝 들어 올린다
		if (LiftHeight > 0.f)
		{
			HitActor->AddActorWorldOffset(FVector(0.f, 0.f, LiftHeight));
		}
	}
}

void ADragSearchStation::DropGrabbed()
{
	if (!Grabbed || LiftHeight <= 0.f) return;

	FVector Center, Extent;
	Grabbed->GetActorBounds(false, Center, Extent);

	// 물건 중심에서 아래로 레이를 쏴서 처음 닿는 모델 찾기 (자기 자신과 붙은 휴대폰·이름표는 제외)
	FCollisionQueryParams Params;
	Params.bTraceComplex = true;
	Params.AddIgnoredActor(this);
	Params.AddIgnoredActor(Grabbed);
	TArray<AActor*> AttachedChildren;
	Grabbed->GetAttachedActors(AttachedChildren, true, true);
	Params.AddIgnoredActors(AttachedChildren);

	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Center, Center - FVector(0.f, 0.f, 50.f), FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), Params);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });
	for (const FHitResult& Hit : Hits)
	{
		if (Hit.GetComponent() && Hit.GetComponent()->IsA<UShapeComponent>()) continue;

		// 물건의 밑면이 닿은 곳에 오도록 높이만 바꾼다
		const float Bottom = Center.Z - Extent.Z;
		Grabbed->AddActorWorldOffset(FVector(0.f, 0.f, Hit.ImpactPoint.Z - Bottom));
		return;
	}
}

void ADragSearchStation::HandleInspectRelease()
{
	DropGrabbed();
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
