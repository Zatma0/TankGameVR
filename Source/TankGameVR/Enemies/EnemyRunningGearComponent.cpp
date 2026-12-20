#include "Enemies/EnemyRunningGearComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	const FName WheelTag(TEXT("Wheel"));
	const FName TrackTag(TEXT("Track"));
	// A jump longer than this in one frame is a teleport, not driving.
	constexpr float MaxStep = 300.0f;
}

UEnemyRunningGearComponent::UEnemyRunningGearComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the drive has moved the vehicle.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UEnemyRunningGearComponent::BeginPlay()
{
	Super::BeginPlay();
	const AActor* Owner = GetOwner();
	LastLocation = Owner->GetActorLocation();
	LastYaw = Owner->GetActorRotation().Yaw;

	TArray<UStaticMeshComponent*> Meshes;
	Owner->GetComponents(Meshes);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		const bool bTrack = Mesh->ComponentHasTag(TrackTag);
		if (!bTrack && !Mesh->ComponentHasTag(WheelTag))
		{
			continue;
		}
		FMovingPart& Part = Parts.AddDefaulted_GetRef();
		Part.Mesh = Mesh;
		Part.bTrack = bTrack;
		Part.Rest = Mesh->GetRelativeRotation().Quaternion();
		Part.SideOffset = Owner->GetActorTransform().InverseTransformPosition(Mesh->GetComponentLocation()).Y;
		Part.Radius = FMath::Max(Mesh->CalcBounds(FTransform::Identity).BoxExtent.Z, 1.0f);
	}
	SetComponentTickEnabled(Parts.Num() > 0);
}

void UEnemyRunningGearComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AActor* Owner = GetOwner();
	const FVector Location = Owner->GetActorLocation();
	const float Yaw = Owner->GetActorRotation().Yaw;
	const float Forward = FVector::DotProduct(Location - LastLocation, Owner->GetActorForwardVector());
	const float Turn = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(LastYaw, Yaw));
	LastLocation = Location;
	LastYaw = Yaw;
	if (FMath::Abs(Forward) > MaxStep || (FMath::IsNearlyZero(Forward, 0.001f) && FMath::IsNearlyZero(Turn, 0.00001f)))
	{
		return;
	}

	for (FMovingPart& Part : Parts)
	{
		UStaticMeshComponent* Mesh = Part.Mesh.Get();
		if (!Mesh)
		{
			continue;
		}
		// The inner side goes slower in a turn and backwards in a pivot.
		Part.Travel += Forward - Turn * Part.SideOffset;
		if (Part.bTrack)
		{
			Mesh->SetCustomPrimitiveDataFloat(0, FMath::Frac(-Part.Travel / LinkPitch));
		}
		else
		{
			const float Angle = FMath::Fmod(FMath::RadiansToDegrees(Part.Travel / Part.Radius), 360.0f);
			Mesh->SetRelativeRotation(FRotator(-Angle, 0.0f, 0.0f).Quaternion() * Part.Rest);
		}
	}
}

float UEnemyRunningGearComponent::GetTravel(const UStaticMeshComponent* Mesh) const
{
	const FMovingPart* Part = Parts.FindByPredicate([Mesh](const FMovingPart& P) { return P.Mesh.Get() == Mesh; });
	return Part ? Part->Travel : 0.0f;
}
