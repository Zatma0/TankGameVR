#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TankBlast.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ETankBlastKind : uint8
{
	/** AP on steel: a spray of glowing splinters and a little smoke. */
	Sparks,
	/** An autocannon round: a few sparks and a wisp, because they come in bursts. */
	SmallHit,
	/** A round into the ground: clods of earth and dust. */
	Dirt,
	/** HE burst: fire, clods and a dark smoke column. */
	HighExplosive,
	/** A vehicle blowing up: the big one, with pieces of it flying off. */
	Vehicle,
	/** Smoke rolling off our own muzzle. */
	Muzzle
};

/**
 * Short visual effect made of a few basic shapes: puffs that swell and fade, pieces that fly and fall. No gameplay.
 * Kept to a handful of parts, because big see-through shapes are what costs the most in a headset.
 */
UCLASS(NotBlueprintable)
class TANKGAMEVR_API ATankBlast : public AActor
{
	GENERATED_BODY()

public:
	ATankBlast();

	/** Direction: away from the surface that was hit, or along the barrel for the muzzle smoke. */
	UFUNCTION(BlueprintCallable, Category = "Blast", meta = (WorldContext = "WorldContext"))
	static ATankBlast* Spawn(const UObject* WorldContext, ETankBlastKind BlastKind, FVector Location, FVector Direction);

	UFUNCTION(BlueprintPure, Category = "Blast")
	ETankBlastKind GetKind() const { return Kind; }

	UFUNCTION(BlueprintPure, Category = "Blast")
	int32 GetPartCount() const { return Puffs.Num() + Pieces.Num(); }

	/** Never more parts than this at once: the oldest blasts make room for the new one. */
	static constexpr int32 MaxPartsAtOnce = 70;

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FPuff
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		TWeakObjectPtr<UMaterialInstanceDynamic> Material;
		FVector Location = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Radius = 100.0f;
		float Opacity = 0.7f;
		float Delay = 0.0f;
		float Life = 1.0f;
	};

	struct FPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FVector Location = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		FVector Size = FVector(10.0);
		FRotator Spin = FRotator::ZeroRotator;
		float Life = 1.0f;
		bool bLanded = false;
	};

	void Build(ETankBlastKind BlastKind, const FVector& Direction);
	void MakeRoom();
	UStaticMeshComponent* AddMesh(UStaticMesh* Mesh);
	void AddPuffs(int32 Count, UMaterialInterface* Material, const FLinearColor& Color, float Opacity, float Radius, float Speed, float Life, const FVector& Direction);
	void AddPieces(int32 Count, UMaterialInterface* Material, float Size, float Speed, float Life, const FVector& Direction, float Cone, bool bStreak);

	UPROPERTY()
	TObjectPtr<UStaticMesh> PuffMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> PieceMesh;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Light;

	// Soft references, so they end up in a packaged build.
	UPROPERTY()
	TSoftObjectPtr<UMaterialInterface> SmokeMaterial;

	UPROPERTY()
	TSoftObjectPtr<UMaterialInterface> FlameMaterial;

	UPROPERTY()
	TSoftObjectPtr<UMaterialInterface> SparkMaterial;

	UPROPERTY()
	TSoftObjectPtr<UMaterialInterface> StoneMaterial;

	UPROPERTY()
	TSoftObjectPtr<UMaterialInterface> WreckMaterial;

	TArray<FPuff> Puffs;
	TArray<FPiece> Pieces;
	ETankBlastKind Kind = ETankBlastKind::Dirt;
	float Age = 0.0f;
	double GroundZ = 0.0;
	float LightPeak = 0.0f;
	float LightTime = 0.4f;
	bool bStreaks = false;
};
