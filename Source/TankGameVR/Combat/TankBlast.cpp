#include "Combat/TankBlast.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	TSoftObjectPtr<UMaterialInterface> BlastMaterial(const TCHAR* Name)
	{
		return TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(FString::Printf(TEXT("/Game/TankGame/Materials/%s.%s"), Name, Name)));
	}

	// Oldest first.
	TArray<TWeakObjectPtr<ATankBlast>> GBlasts;

	const FLinearColor DustColor(0.15f, 0.11f, 0.07f);
	const FLinearColor DarkSmoke(0.030f, 0.028f, 0.026f);
	const FLinearColor GunSmoke(0.32f, 0.31f, 0.29f);
	const FLinearColor FireColor(1.0f, 0.25f, 0.03f);
}

ATankBlast::ATankBlast()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	PuffMesh = Sphere.Object;
	PieceMesh = Cube.Object;
	SmokeMaterial = BlastMaterial(TEXT("MI_Blast_Smoke"));
	FlameMaterial = BlastMaterial(TEXT("MI_Blast_Fire"));
	SparkMaterial = BlastMaterial(TEXT("MI_Tank_Tracer"));
	StoneMaterial = BlastMaterial(TEXT("MI_Env_Rock"));
	WreckMaterial = BlastMaterial(TEXT("MI_Enemy_Wreck"));

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(GetRootComponent());
	Light->SetRelativeLocation(FVector(0.0, 0.0, 120.0));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.0f);
	Light->SetLightColor(FLinearColor(1.0f, 0.5f, 0.18f));
	Light->SetCastShadows(false);
}

ATankBlast* ATankBlast::Spawn(const UObject* WorldContext, ETankBlastKind BlastKind, FVector Location, FVector Direction)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || World->bIsTearingDown)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATankBlast* Blast = World->SpawnActor<ATankBlast>(Location, FRotator::ZeroRotator, Params);
	if (Blast)
	{
		Blast->Build(BlastKind, Direction.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector));
		Blast->MakeRoom();
	}
	return Blast;
}

void ATankBlast::MakeRoom()
{
	int32 Parts = GetPartCount();
	TArray<ATankBlast*> TooMany;
	for (int32 Index = GBlasts.Num() - 1; Index >= 0; --Index)
	{
		ATankBlast* Other = GBlasts[Index].Get();
		if (Other && Other->GetWorld() == GetWorld())
		{
			Parts += Other->GetPartCount();
			if (Parts > MaxPartsAtOnce)
			{
				TooMany.Add(Other);
			}
		}
	}
	GBlasts.Add(this);
	for (ATankBlast* Other : TooMany)
	{
		Other->Destroy();
	}
}

void ATankBlast::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GBlasts.RemoveAll([this](const TWeakObjectPtr<ATankBlast>& Blast) { return !Blast.IsValid() || Blast.Get() == this; });
	Super::EndPlay(EndPlayReason);
}

UStaticMeshComponent* ATankBlast::AddMesh(UStaticMesh* Mesh)
{
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
	Component->SetStaticMesh(Mesh);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetCastShadow(false);
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetupAttachment(GetRootComponent());
	Component->SetUsingAbsoluteLocation(true);
	Component->SetUsingAbsoluteRotation(true);
	Component->SetUsingAbsoluteScale(true);
	Component->RegisterComponent();
	return Component;
}

void ATankBlast::AddPuffs(int32 Count, UMaterialInterface* Material, const FLinearColor& Color, float Opacity, float Radius, float Speed, float Life, const FVector& Direction)
{
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FPuff& Puff = Puffs.AddDefaulted_GetRef();
		// Each one a little further along and later, so they roll out instead of popping up as one ball.
		const float Share = Count > 1 ? static_cast<float>(Index) / (Count - 1) : 0.0f;
		Puff.Location = GetActorLocation() + Direction * Radius * 0.5 + FMath::VRand() * Radius * 0.35;
		Puff.Velocity = (Direction + FMath::VRand() * 0.35) * Speed * FMath::Lerp(0.4f, 1.0f, Share);
		Puff.Radius = Radius * FMath::FRandRange(0.75f, 1.15f);
		Puff.Opacity = Opacity;
		Puff.Delay = Share * 0.12f;
		Puff.Life = Life * FMath::FRandRange(0.75f, 1.0f);
		UStaticMeshComponent* Mesh = AddMesh(PuffMesh);
		Mesh->SetVisibility(false);
		Puff.Mesh = Mesh;
		if (Material)
		{
			UMaterialInstanceDynamic* Dynamic = Mesh->CreateDynamicMaterialInstance(0, Material);
			Dynamic->SetVectorParameterValue(TEXT("Color"), Color);
			Dynamic->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.0f, 50.0f));
			Dynamic->SetScalarParameterValue(TEXT("Opacity"), Opacity);
			Puff.Material = Dynamic;
		}
	}
}

void ATankBlast::AddPieces(int32 Count, UMaterialInterface* Material, float Size, float Speed, float Life, const FVector& Direction, float Cone, bool bStreak)
{
	bStreaks = bStreak;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FPiece& Piece = Pieces.AddDefaulted_GetRef();
		Piece.Location = GetActorLocation() + Direction * 15.0;
		Piece.Velocity = FMath::VRandCone(Direction, FMath::DegreesToRadians(Cone)) * Speed * FMath::FRandRange(0.4f, 1.0f);
		Piece.Size = bStreak ? FVector(Size * 5.0, Size * 0.5, Size * 0.5)
			: FVector(FMath::FRandRange(0.6, 1.4), FMath::FRandRange(0.6, 1.4), FMath::FRandRange(0.4, 1.0)) * Size;
		Piece.Spin = FRotator(FMath::FRandRange(-500.0, 500.0), FMath::FRandRange(-500.0, 500.0), 0.0);
		Piece.Life = Life * FMath::FRandRange(0.6f, 1.0f);
		UStaticMeshComponent* Mesh = AddMesh(PieceMesh);
		if (Material)
		{
			Mesh->SetMaterial(0, Material);
		}
		Mesh->SetWorldLocation(Piece.Location);
		Mesh->SetWorldScale3D(Piece.Size / 100.0);
		Piece.Mesh = Mesh;
	}
}

void ATankBlast::Build(ETankBlastKind BlastKind, const FVector& Direction)
{
	Kind = BlastKind;
	UMaterialInterface* Smoke = SmokeMaterial.LoadSynchronous();
	UMaterialInterface* Flame = FlameMaterial.LoadSynchronous();
	const FVector Up = (Direction + FVector(0.0, 0.0, 1.5)).GetSafeNormal();

	switch (Kind)
	{
	case ETankBlastKind::Sparks:
		AddPieces(9, SparkMaterial.LoadSynchronous(), 5.0f, 1500.0f, 0.5f, Direction, 55.0f, true);
		AddPuffs(2, Smoke, GunSmoke, 0.7f, 80.0f, 120.0f, 1.0f, Up);
		break;
	case ETankBlastKind::SmallHit:
		AddPieces(3, SparkMaterial.LoadSynchronous(), 3.0f, 900.0f, 0.3f, Direction, 50.0f, true);
		AddPuffs(1, Smoke, GunSmoke, 0.5f, 35.0f, 80.0f, 0.6f, Direction);
		break;
	case ETankBlastKind::Dirt:
		AddPieces(7, StoneMaterial.LoadSynchronous(), 16.0f, 900.0f, 1.6f, Up, 40.0f, false);
		AddPuffs(3, Smoke, DustColor, 0.95f, 160.0f, 260.0f, 1.6f, Up);
		break;
	case ETankBlastKind::HighExplosive:
		AddPieces(8, StoneMaterial.LoadSynchronous(), 20.0f, 1300.0f, 1.8f, Up, 55.0f, false);
		AddPuffs(2, Flame, FireColor, 1.0f, 200.0f, 250.0f, 0.5f, Up);
		AddPuffs(4, Smoke, DarkSmoke, 0.95f, 230.0f, 380.0f, 2.6f, Up);
		LightPeak = 500.0f;
		break;
	case ETankBlastKind::Vehicle:
		AddPieces(10, WreckMaterial.LoadSynchronous(), 38.0f, 1500.0f, 2.6f, Up, 60.0f, false);
		AddPuffs(3, Flame, FireColor, 1.0f, 300.0f, 320.0f, 0.7f, Up);
		AddPuffs(4, Smoke, DarkSmoke, 0.95f, 340.0f, 450.0f, 3.5f, Up);
		LightPeak = 1200.0f;
		LightTime = 0.6f;
		break;
	case ETankBlastKind::Muzzle:
		AddPuffs(4, Smoke, GunSmoke, 0.6f, 100.0f, 650.0f, 1.1f, Direction);
		break;
	}

	// Pieces stop on the ground below; one look down is enough for all of them.
	GroundZ = GetActorLocation().Z - 2000.0;
	if (Pieces.Num() > 0)
	{
		FHitResult Hit;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(TankBlastGround), false, this);
		const FVector From = GetActorLocation() + FVector(0.0, 0.0, 50.0);
		if (GetWorld()->LineTraceSingleByObjectType(Hit, From, From - FVector(0.0, 0.0, 2000.0), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			GroundZ = Hit.ImpactPoint.Z;
		}
	}
	Light->SetAttenuationRadius(Kind == ETankBlastKind::Vehicle ? 3000.0f : 2000.0f);
	Light->SetIntensity(LightPeak);

	float Longest = LightTime;
	for (const FPuff& Puff : Puffs)
	{
		Longest = FMath::Max(Longest, Puff.Delay + Puff.Life);
	}
	for (const FPiece& Piece : Pieces)
	{
		Longest = FMath::Max(Longest, Piece.Life);
	}
	SetLifeSpan(Longest + 0.1f);
}

void ATankBlast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (LightPeak > 0.0f)
	{
		Light->SetIntensity(LightPeak * FMath::Square(1.0f - FMath::Clamp(Age / LightTime, 0.0f, 1.0f)));
	}

	for (FPuff& Puff : Puffs)
	{
		UStaticMeshComponent* Mesh = Puff.Mesh.Get();
		const float T = (Age - Puff.Delay) / Puff.Life;
		if (!Mesh || T < 0.0f)
		{
			continue;
		}
		if (T >= 1.0f)
		{
			Mesh->SetVisibility(false);
			continue;
		}
		// Shoots out, slows down, then just drifts up.
		Puff.Velocity *= FMath::Exp(-2.5f * DeltaSeconds);
		Puff.Location += (Puff.Velocity + FVector(0.0, 0.0, 45.0)) * DeltaSeconds;
		const float Swell = 1.0f - FMath::Pow(1.0f - T, 3.0f);
		Mesh->SetVisibility(true);
		Mesh->SetWorldLocation(Puff.Location);
		Mesh->SetWorldScale3D(FVector(Puff.Radius * (0.25f + 0.75f * Swell) / 50.0f));
		if (UMaterialInstanceDynamic* Material = Puff.Material.Get())
		{
			// Torn apart by the noise first, the rest fades.
			Material->SetScalarParameterValue(TEXT("Erode"), FMath::Lerp(0.35f, 1.5f, T));
			Material->SetScalarParameterValue(TEXT("Opacity"), Puff.Opacity * FMath::Min(1.0f, (1.0f - T) * 2.5f));
		}
	}

	for (FPiece& Piece : Pieces)
	{
		UStaticMeshComponent* Mesh = Piece.Mesh.Get();
		if (!Mesh)
		{
			continue;
		}
		if (Age >= Piece.Life)
		{
			Mesh->SetVisibility(false);
			continue;
		}
		if (!Piece.bLanded)
		{
			Piece.Velocity.Z -= 980.0 * DeltaSeconds;
			Piece.Location += Piece.Velocity * DeltaSeconds;
			if (Piece.Location.Z <= GroundZ)
			{
				Piece.Location.Z = GroundZ;
				Piece.bLanded = true;
			}
			Mesh->SetWorldLocation(Piece.Location);
			if (bStreaks)
			{
				Mesh->SetWorldRotation(Piece.Velocity.Rotation());
			}
			else
			{
				Mesh->AddWorldRotation(Piece.Spin * DeltaSeconds);
			}
		}
		// Gone bit by bit instead of all at once.
		const float Left = FMath::Clamp((Piece.Life - Age) / 0.3f, 0.0f, 1.0f);
		Mesh->SetWorldScale3D(Piece.Size * Left / 100.0);
	}
}
