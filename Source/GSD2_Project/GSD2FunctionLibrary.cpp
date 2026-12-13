#include "GSD2FunctionLibrary.h"
#include "GSD2GameInstance.h"
#include "GSD2_ProjectPlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void UGSD2FunctionLibrary::ShowMessage(const FString& Message, FLinearColor Color, float Duration)
{
	if (GEngine && !Message.IsEmpty())
	{
		GEngine->AddOnScreenDebugMessage(-1, Duration, Color.ToFColor(true), Message);
	}
}

void UGSD2FunctionLibrary::ShowMonologue(const UObject* WorldContextObject, const FString& Message, float Duration)
{
	if (Message.IsEmpty()) return;

	AGSD2_ProjectPlayerController* PC = Cast<AGSD2_ProjectPlayerController>(UGameplayStatics::GetPlayerController(WorldContextObject, 0));
	if (PC)
	{
		PC->ShowSubtitle(FText::FromString(TEXT("김상명")), FText::FromString(Message), Duration);
	}
	else
	{
		ShowMessage(Message);
	}
}

void UGSD2FunctionLibrary::FaceCamera(const UObject* WorldContextObject, USceneComponent* Component)
{
	if (!Component) return;

	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(WorldContextObject, 0);
	if (!Camera) return;

	const FVector ToCamera = Camera->GetCameraLocation() - Component->GetComponentLocation();
	Component->SetWorldRotation(FRotator(0.f, ToCamera.Rotation().Yaw, 0.f));
}

void UGSD2FunctionLibrary::SetProgressFlag(const UObject* WorldContextObject, FName Flag)
{
	if (Flag.IsNone()) return;

	if (UGSD2GameInstance* GI = Cast<UGSD2GameInstance>(UGameplayStatics::GetGameInstance(WorldContextObject)))
	{
		GI->SetFlag(Flag);
	}
}

bool UGSD2FunctionLibrary::HasProgressFlag(const UObject* WorldContextObject, FName Flag)
{
	if (Flag.IsNone()) return true;

	const UGSD2GameInstance* GI = Cast<UGSD2GameInstance>(UGameplayStatics::GetGameInstance(WorldContextObject));
	return GI ? GI->HasFlag(Flag) : true;
}

void UGSD2FunctionLibrary::UpdateObjectiveAndHint(const UObject* WorldContextObject, const FText& Objective, const FText& Hint)
{
	UGSD2GameInstance* GI = Cast<UGSD2GameInstance>(UGameplayStatics::GetGameInstance(WorldContextObject));
	if (!GI) return;

	if (!Objective.IsEmpty())
	{
		GI->SetObjective(Objective);
	}
	if (!Hint.IsEmpty())
	{
		GI->SetHint(Hint);
	}
}

USoundBase* UGSD2FunctionLibrary::LoadSound(FName SoundName)
{
	if (SoundName.IsNone()) return nullptr;

	// 예: S_DoorOpen 이면 /Game/Yonggyu/Sound/S_DoorOpen.S_DoorOpen
	const FString Path = FString::Printf(TEXT("/Game/Yonggyu/Sound/%s.%s"), *SoundName.ToString(), *SoundName.ToString());
	return LoadObject<USoundBase>(nullptr, *Path);
}

void UGSD2FunctionLibrary::PlaySFX(const UObject* WorldContextObject, FName SoundName, const AActor* AtActor, float Volume)
{
	USoundBase* Sound = LoadSound(SoundName);
	if (!Sound) return;

	if (AtActor)
	{
		// 3D: 그 물체가 있는 곳에서 소리가 난다 (거리 감쇠는 사운드 에셋의 Attenuation 설정)
		UGameplayStatics::PlaySoundAtLocation(WorldContextObject, Sound, AtActor->GetActorLocation(), Volume);
	}
	else
	{
		UGameplayStatics::PlaySound2D(WorldContextObject, Sound, Volume);
	}
}
