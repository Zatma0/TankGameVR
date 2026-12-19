#include "Game/TankLevelSetupSubsystem.h"
#include "Combat/TankHealthComponent.h"
#include "Enemies/TankEnemy.h"
#include "Game/TankArenaDirector.h"
#include "Tank/TankVehicle.h"
#include "TankGameVR.h"
#include "Blueprint/UserWidget.h"
#include "Components/BoxComponent.h"
#include "Components/BrushComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "PhysicsEngine/BodySetup.h"
#include "TimerManager.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace
{
	TAutoConsoleVariable<int32> CVarLevelSetup(TEXT("Tank.LevelSetup"), 1,
		TEXT("0: do not add a director, navigation, blockers or real enemies for placeholder ones at run time."));

	const TCHAR* const DirectorClassPath = TEXT("/Game/TankGame/Blueprints/Game/BP_TankArenaDirector.BP_TankArenaDirector_C");

	// Ugurkan's Blueprints. Only looked up by name, so a checkout without them just skips that part.
	const TCHAR* const PlaceholderEnemyPackage = TEXT("/Game/TankGame/Ugurkan/BPs/Gameplay/BP_EnemyBase");
	const TCHAR* const SpawnerPackage = TEXT("/Game/TankGame/Ugurkan/BPs/Gameplay/BP_EnemySpawner");
	const FName SpawnerWaveProperty(TEXT("WaveCount"));
	const FName SpawnerForceProperty(TEXT("TotalWaveForce"));
	const FName SpawnerActiveProperty(TEXT("WaveActive"));
	const FName SpawnerAllSentProperty(TEXT("SpawnOver"));
	const FName SpawnerTimerProperty(TEXT("TimerHandle"));
	const FName SpawnerHudProperty(TEXT("WBP_Ref"));
	const FName HudCountdownProperty(TEXT("WBP_WaveTimer"));
	const FName SpawnerWaveOverEvent(TEXT("WaveOver"));
	// His spawner names the DT row (Tank_Row, ArmoredCar_Row, AntiTank_Row) on the enemy right after spawning it.
	const FName PlaceholderRowProperty(TEXT("EnemyBase_RowName"));

	UClass* LoadBlueprintClassIfThere(const FString& Package)
	{
		if (!FPackageName::DoesPackageExist(Package))
		{
			return nullptr;
		}
		return LoadObject<UClass>(nullptr, *(Package + TEXT(".") + FPackageName::GetShortName(Package) + TEXT("_C")));
	}

	/** Value of a byte or enum variable, whichever way the Blueprint declared it. */
	int32 ReadIndex(const UObject* Object, FName PropertyName)
	{
		const FProperty* Property = Object->GetClass()->FindPropertyByName(PropertyName);
		if (const FEnumProperty* Enum = CastField<FEnumProperty>(Property))
		{
			return static_cast<int32>(Enum->GetUnderlyingProperty()->GetUnsignedIntPropertyValue(Enum->ContainerPtrToValuePtr<void>(Object)));
		}
		if (const FNumericProperty* Number = CastField<FNumericProperty>(Property))
		{
			return static_cast<int32>(Number->GetSignedIntPropertyValue(Number->ContainerPtrToValuePtr<void>(Object)));
		}
		return 0;
	}

	bool ReadBool(const UObject* Object, FName PropertyName)
	{
		const FBoolProperty* Property = FindFProperty<FBoolProperty>(Object->GetClass(), PropertyName);
		return Property && Property->GetPropertyValue_InContainer(Object);
	}

	double ReadNumber(const UObject* Object, FName PropertyName)
	{
		const FNumericProperty* Property = FindFProperty<FNumericProperty>(Object->GetClass(), PropertyName);
		return Property && Property->IsFloatingPoint() ? Property->GetFloatingPointPropertyValue(Property->ContainerPtrToValuePtr<void>(Object)) : 0.0;
	}

	void WriteNumber(UObject* Object, FName PropertyName, double Value)
	{
		const FNumericProperty* Property = FindFProperty<FNumericProperty>(Object->GetClass(), PropertyName);
		if (Property && Property->IsFloatingPoint())
		{
			Property->SetFloatingPointPropertyValue(Property->ContainerPtrToValuePtr<void>(Object), Value);
		}
	}

	FTimerHandle* FindTimer(AActor* Actor, FName PropertyName)
	{
		const FStructProperty* Property = FindFProperty<FStructProperty>(Actor->GetClass(), PropertyName);
		return Property && Property->Struct == FTimerHandle::StaticStruct() ? Property->ContainerPtrToValuePtr<FTimerHandle>(Actor) : nullptr;
	}

	UUserWidget* FindHud(const AActor* LevelSpawner)
	{
		const FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(LevelSpawner->GetClass(), SpawnerHudProperty);
		return Property ? Cast<UUserWidget>(Property->GetObjectPropertyValue_InContainer(LevelSpawner)) : nullptr;
	}

	/** Enemy type from the DT row name the spawner gave it, -1 if there is none. */
	int32 TypeFromRowName(const UObject* Object)
	{
		const FNameProperty* Property = FindFProperty<FNameProperty>(Object->GetClass(), PlaceholderRowProperty);
		const FString Row = Property ? Property->GetPropertyValue_InContainer(Object).ToString() : FString();
		if (Row.Contains(TEXT("AntiTank")))
		{
			return static_cast<int32>(ETankEnemyType::AntiTank);
		}
		if (Row.Contains(TEXT("ArmoredCar")))
		{
			return static_cast<int32>(ETankEnemyType::ArmoredCar);
		}
		if (Row.Contains(TEXT("Tank")))
		{
			return static_cast<int32>(ETankEnemyType::Tank);
		}
		return -1;
	}

	/** Fires a Blueprint event dispatcher by name; object inputs get the actor itself. */
	void CallDispatcher(AActor* Actor, FName EventName)
	{
		const FMulticastDelegateProperty* Event = FindFProperty<FMulticastDelegateProperty>(Actor->GetClass(), EventName);
		const FMulticastScriptDelegate* Delegate = Event ? Event->GetMulticastDelegate(Event->ContainerPtrToValuePtr<void>(Actor)) : nullptr;
		if (!Delegate || !Event->SignatureFunction)
		{
			return;
		}
		FStructOnScope Params(Event->SignatureFunction);
		for (TFieldIterator<FObjectPropertyBase> It(Event->SignatureFunction); It; ++It)
		{
			if (Actor->IsA(It->PropertyClass))
			{
				It->SetObjectPropertyValue_InContainer(Params.GetStructMemory(), Actor);
			}
		}
		Delegate->ProcessDelegate<UObject>(Params.GetStructMemory());
	}
}

bool UTankLevelSetupSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UTankLevelSetupSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTankLevelSetupSubsystem, STATGROUP_Tickables);
}

void UTankLevelSetupSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (CVarLevelSetup.GetValueOnGameThread() == 0)
	{
		return;
	}
	if (!PlaceholderClass)
	{
		PlaceholderClass = LoadBlueprintClassIfThere(PlaceholderEnemyPackage);
	}
	SpawnerClass = LoadBlueprintClassIfThere(SpawnerPackage);
	RememberSpawnerSettings();
	WatchForPlaceholders();
	// Only levels that are meant for the tank.
	for (TActorIterator<ATankVehicle> It(&InWorld); It; ++It)
	{
		BindPlayer();
		SetUpLevel();
		break;
	}
}

void UTankLevelSetupSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld(); World && SpawnHandle.IsValid())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	SpawnHandle.Reset();
	Super::Deinitialize();
}

void UTankLevelSetupSubsystem::SetUpLevel()
{
	UWorld* World = GetWorld();
	if (bSetUp || !World)
	{
		return;
	}
	bSetUp = true;
	// Our own waves to begin with. A spawner of the level's own takes over once it really sends an enemy.
	ATankArenaDirector* Director = GetOrCreateDirector(false);
	if (!Director)
	{
		return;
	}
	if (Director->bBlockMeshesWithoutCollision)
	{
		BlockMeshesWithoutCollision();
	}
	if (Director->bCreateNavigationIfMissing)
	{
		FVector Center = Director->GetActorLocation();
		for (TActorIterator<ATankVehicle> It(World); It; ++It)
		{
			Center = It->GetActorLocation();
			break;
		}
		CreateNavigationIfMissing(Center, Director->AutoNavigationSize);
	}
}

ATankArenaDirector* UTankLevelSetupSubsystem::GetOrCreateDirector(bool bExternalWaves)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	ATankArenaDirector* Director = ATankArenaDirector::GetDirector(World);
	if (!Director)
	{
		UClass* Class = LoadObject<UClass>(nullptr, DirectorClassPath);
		if (!Class || !Class->IsChildOf(ATankArenaDirector::StaticClass()))
		{
			Class = ATankArenaDirector::StaticClass();
		}
		FTransform Where = FTransform::Identity;
		for (TActorIterator<ATankVehicle> It(World); It; ++It)
		{
			Where.SetLocation(It->GetActorLocation());
			break;
		}
		Director = World->SpawnActorDeferred<ATankArenaDirector>(Class, Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Director)
		{
			return nullptr;
		}
		Director->SetExternalWaves(bExternalWaves);
		Director->FinishSpawning(Where);
		UE_LOG(LogTankGame, Log, TEXT("%s has no arena director, added one%s"), *World->GetMapName(), bExternalWaves ? TEXT(" (the level's own spawner decides the waves)") : TEXT(""));
	}
	else if (bExternalWaves && !Director->HasExternalWaves())
	{
		Director->SetExternalWaves(true);
	}
	return Director;
}

bool UTankLevelSetupSubsystem::CreateNavigationIfMissing(FVector Center, FVector Size)
{
	UWorld* World = GetWorld();
	UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	if (!Nav || Size.GetMin() <= 0.0)
	{
		return false;
	}
	for (TActorIterator<ANavMeshBoundsVolume> It(World); It; ++It)
	{
		// The level brings its own.
		return false;
	}
	ANavMeshBoundsVolume* Volume = World->SpawnActor<ANavMeshBoundsVolume>(Center, FRotator::ZeroRotator);
	UBrushComponent* Brush = Volume ? Volume->GetBrushComponent() : nullptr;
	if (!Brush)
	{
		return false;
	}
	// A volume made at run time has no brush shape; its bounds come from this box instead.
	UBodySetup* Shape = NewObject<UBodySetup>(Brush);
	Shape->AggGeom.BoxElems.Add(FKBoxElem(Size.X, Size.Y, Size.Z));
	Brush->BrushBodySetup = Shape;
	Brush->UpdateBounds();
	Nav->OnNavigationBoundsUpdated(Volume);
	UE_LOG(LogTankGame, Log, TEXT("%s has no NavMeshBoundsVolume, building navigation for %.0f x %.0f m around the player"),
		*World->GetMapName(), Size.X / 100.0, Size.Y / 100.0);
	return true;
}

int32 UTankLevelSetupSubsystem::BlockMeshesWithoutCollision(float MinSize)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}
	TArray<FVector> Tanks;
	for (TActorIterator<ATankVehicle> It(World); It; ++It)
	{
		Tanks.Add(It->GetActorLocation());
	}
	int32 Added = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (*It == BlockerHolder)
		{
			continue;
		}
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			const UStaticMesh* Asset = Mesh->GetStaticMesh();
			const UBodySetup* Body = Asset ? Asset->GetBodySetup() : nullptr;
			// Solid level geometry that vehicles and shells would pass straight through.
			if (!Body || BlockedMeshes.Contains(Mesh) || Mesh->Mobility == EComponentMobility::Movable || Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
				|| Mesh->GetCollisionResponseToChannel(ECC_WorldDynamic) != ECR_Block
				|| Body->AggGeom.GetElementCount() > 0 || Body->CollisionTraceFlag == CTF_UseComplexAsSimple)
			{
				continue;
			}
			const FBox Local = Asset->GetBoundingBox();
			const FTransform MeshTransform = Mesh->GetComponentTransform();
			const FVector Size = Local.GetSize() * MeshTransform.GetScale3D().GetAbs();
			// Buildings, not props.
			if (Size.GetMin() < MinSize)
			{
				continue;
			}
			// Never box in a tank (a mesh that is the ground or a shell around the play area).
			const FBox Roomy = Local.ExpandBy(FVector(200.0) / MeshTransform.GetScale3D().GetAbs().ComponentMax(FVector(0.01)));
			const bool bHoldsTank = Tanks.ContainsByPredicate([&](const FVector& Tank) { return Roomy.IsInside(MeshTransform.InverseTransformPosition(Tank)); });
			if (bHoldsTank)
			{
				UE_LOG(LogTankGame, Log, TEXT("%s has no simple collision but the tank stands inside its bounds, left open"), *Asset->GetName());
				continue;
			}
			if (!BlockerHolder)
			{
				BlockerHolder = World->SpawnActor<AActor>();
				USceneComponent* Root = NewObject<USceneComponent>(BlockerHolder, TEXT("Root"));
				Root->SetMobility(EComponentMobility::Static);
				BlockerHolder->SetRootComponent(Root);
				Root->RegisterComponent();
			}
			UBoxComponent* Box = NewObject<UBoxComponent>(BlockerHolder);
			Box->SetMobility(EComponentMobility::Static);
			Box->SetBoxExtent(Local.GetExtent(), false);
			Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Box->SetCanEverAffectNavigation(true);
			Box->SetupAttachment(BlockerHolder->GetRootComponent());
			Box->SetRelativeTransform(FTransform(MeshTransform.GetRotation(), MeshTransform.TransformPosition(Local.GetCenter()), MeshTransform.GetScale3D()));
			Box->RegisterComponent();
			BlockedMeshes.Add(Mesh);
			++Added;
			UE_LOG(LogTankGame, Log, TEXT("%s (%s) has no simple collision, blocking its bounding box (%.0f x %.0f x %.0f m)"),
				*Asset->GetName(), *It->GetName(), Size.X / 100.0, Size.Y / 100.0, Size.Z / 100.0);
		}
	}
	Blockers += Added;
	return Added;
}

void UTankLevelSetupSubsystem::SetPlaceholderEnemyClass(UClass* EnemyClass, FName TypeProperty, FName DiedEvent)
{
	PlaceholderClass = EnemyClass;
	PlaceholderTypeProperty = TypeProperty;
	PlaceholderDiedEvent = DiedEvent;
	WatchForPlaceholders();
}

void UTankLevelSetupSubsystem::WatchForPlaceholders()
{
	UWorld* World = GetWorld();
	if (!World || !PlaceholderClass)
	{
		return;
	}
	if (!SpawnHandle.IsValid())
	{
		SpawnHandle = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UTankLevelSetupSubsystem::HandleActorSpawned));
	}
	for (TActorIterator<AActor> It(World, PlaceholderClass); It; ++It)
	{
		HandleActorSpawned(*It);
	}
}

void UTankLevelSetupSubsystem::HandleActorSpawned(AActor* Actor)
{
	// Its variables are only set once it has finished spawning, so it is handled on the next tick.
	if (Actor && PlaceholderClass && Actor->IsA(PlaceholderClass) && !Actor->IsA<ATankEnemy>() && !GetReplacement(Actor))
	{
		Pending.AddUnique(Actor);
	}
}

ATankEnemy* UTankLevelSetupSubsystem::GetReplacement(const AActor* Placeholder) const
{
	for (const FSwap& Swap : Swaps)
	{
		if (Swap.Placeholder.Get() == Placeholder)
		{
			return Swap.Ours.Get();
		}
	}
	return nullptr;
}

void UTankLevelSetupSubsystem::TakeOver(AActor* Placeholder)
{
	if (Placeholder->IsHidden())
	{
		return;
	}
	// It stays as a hidden stand-in, so whatever its spawner tracks still exists.
	Placeholder->SetActorHiddenInGame(true);
	Placeholder->SetActorEnableCollision(false);
	Placeholder->SetActorTickEnabled(false);
	TInlineComponentArray<UActorComponent*> Parts(Placeholder);
	for (UActorComponent* Part : Parts)
	{
		Part->SetComponentTickEnabled(false);
	}
	// The spawner ends its wave on any enemy that goes, also on those it clears away itself, so one kill skipped several
	// waves. PaceSpawner tells it when the wave is really over.
	AActor* LevelSpawner = FindSpawner();
	const FMulticastInlineDelegateProperty* Event = FindFProperty<FMulticastInlineDelegateProperty>(Placeholder->GetClass(), PlaceholderDiedEvent);
	if (Event && CanPace(LevelSpawner))
	{
		Event->ContainerPtrToValuePtr<FMulticastScriptDelegate>(Placeholder)->RemoveAll(LevelSpawner);
	}
}

void UTankLevelSetupSubsystem::Replace(AActor* Placeholder)
{
	const ATankArenaDirector* Before = ATankArenaDirector::GetDirector(GetWorld());
	const bool bHandOver = !Before || !Before->HasExternalWaves();
	ATankArenaDirector* Director = GetOrCreateDirector(true);
	if (!Director)
	{
		return;
	}
	if (bHandOver)
	{
		UE_LOG(LogTankGame, Log, TEXT("The level's own spawner has started sending enemies: the director leaves the waves to it"));
	}
	const int32 FromRow = TypeFromRowName(Placeholder);
	const ETankEnemyType Type = static_cast<ETankEnemyType>(FMath::Clamp(FromRow >= 0 ? FromRow : ReadIndex(Placeholder, PlaceholderTypeProperty), 0, 2));
	const FTransform Where = Director->FindEnemySpotNear(Placeholder->GetActorLocation(), Type);
	ATankEnemy* Ours = Director->SpawnEnemy(Type, Where);
	if (!Ours)
	{
		return;
	}
	Placeholder->AttachToActor(Ours, FAttachmentTransformRules::SnapToTargetNotIncludingScale);

	FSwap& Swap = Swaps.AddDefaulted_GetRef();
	Swap.Placeholder = Placeholder;
	Swap.Ours = Ours;
	Ours->GetHealth()->OnDied.AddUniqueDynamic(this, &UTankLevelSetupSubsystem::HandleOursDied);
	Ours->OnDestroyed.AddUniqueDynamic(this, &UTankLevelSetupSubsystem::HandleActorDestroyed);
	Placeholder->OnDestroyed.AddUniqueDynamic(this, &UTankLevelSetupSubsystem::HandleActorDestroyed);
	++Replaced;
	UE_LOG(LogTankGame, Log, TEXT("%s from the level's spawner is now %s at %s"), *Placeholder->GetName(), *Ours->GetName(), *Where.GetLocation().ToCompactString());
}

// In both handlers the entry is taken out first and the list is not touched again: telling the spawner can end its wave,
// which destroys the other enemies and changes the list right here.
void UTankLevelSetupSubsystem::HandleOursDied(UTankHealthComponent* HealthComponent, AActor* Killer)
{
	const AActor* Dead = HealthComponent ? HealthComponent->GetOwner() : nullptr;
	const int32 Index = Dead ? Swaps.IndexOfByPredicate([Dead](const FSwap& Swap) { return Swap.Ours.Get() == Dead; }) : INDEX_NONE;
	if (Index == INDEX_NONE)
	{
		return;
	}
	const TWeakObjectPtr<AActor> Placeholder = Swaps[Index].Placeholder;
	Swaps.RemoveAt(Index);
	if (Placeholder.IsValid())
	{
		// Tell its spawner the way its own enemy would have.
		CallDispatcher(Placeholder.Get(), PlaceholderDiedEvent);
	}
	if (Placeholder.IsValid())
	{
		Placeholder->Destroy();
	}
}

void UTankLevelSetupSubsystem::HandleActorDestroyed(AActor* Actor)
{
	const int32 Index = Actor ? Swaps.IndexOfByPredicate([Actor](const FSwap& Swap) { return Swap.Ours.Get() == Actor || Swap.Placeholder.Get() == Actor; }) : INDEX_NONE;
	if (Index == INDEX_NONE)
	{
		return;
	}
	const FSwap Swap = Swaps[Index];
	Swaps.RemoveAt(Index);
	ATankEnemy* Ours = Swap.Ours.Get();
	if (Ours == Actor)
	{
		// Ours was removed without being killed (restart): take the stand-in along.
		if (AActor* Placeholder = Swap.Placeholder.Get())
		{
			Placeholder->Destroy();
		}
	}
	else if (Ours && !Ours->IsWrecked())
	{
		// The spawner removed its enemy: ours goes too, unless it is already a wreck.
		Ours->Destroy();
	}
}

void UTankLevelSetupSubsystem::BindPlayer()
{
	if (PlayerHealth.IsValid())
	{
		return;
	}
	for (TActorIterator<ATankVehicle> It(GetWorld()); It; ++It)
	{
		if (UTankHealthComponent* Health = It->FindComponentByClass<UTankHealthComponent>())
		{
			PlayerHealth = Health;
			Health->OnDied.AddUniqueDynamic(this, &UTankLevelSetupSubsystem::HandlePlayerDied);
		}
		break;
	}
}

AActor* UTankLevelSetupSubsystem::FindSpawner()
{
	if (!Spawner.IsValid() && SpawnerClass)
	{
		for (TActorIterator<AActor> It(GetWorld(), SpawnerClass); It; ++It)
		{
			Spawner = *It;
			break;
		}
	}
	return Spawner.Get();
}

void UTankLevelSetupSubsystem::HandlePlayerDied(UTankHealthComponent* HealthComponent, AActor* Killer)
{
	// Not its own PlayerDeath event: that one closes the game.
	StopSpawner();
}

void UTankLevelSetupSubsystem::RememberSpawnerSettings()
{
	const AActor* LevelSpawner = FindSpawner();
	if (!LevelSpawner)
	{
		return;
	}
	SpawnerSettings.Reset();
	const UObject* Defaults = SpawnerClass->GetDefaultObject();
	for (TFieldIterator<FProperty> It(SpawnerClass, EFieldIteratorFlags::ExcludeSuper); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_Edit) && !It->IsA<FObjectPropertyBase>() && !It->Identical_InContainer(LevelSpawner, Defaults))
		{
			FString Value;
			It->ExportTextItem_InContainer(Value, LevelSpawner, nullptr, nullptr, PPF_None);
			SpawnerSettings.Add(It->GetFName(), Value);
		}
	}
}

void UTankLevelSetupSubsystem::StopSpawner()
{
	AActor* LevelSpawner = FindSpawner();
	if (!LevelSpawner)
	{
		return;
	}
	UE_LOG(LogTankGame, Log, TEXT("Player tank destroyed, %s stops until the restart"), *LevelSpawner->GetName());
	SpawnerStart = LevelSpawner->GetActorTransform();
	if (UUserWidget* Hud = FindHud(LevelSpawner))
	{
		Hud->RemoveFromParent();
	}
	Spawner.Reset();
	LevelSpawner->Destroy();
	for (const TWeakObjectPtr<AActor>& Waiting : TArray<TWeakObjectPtr<AActor>>(Pending))
	{
		if (Waiting.IsValid())
		{
			Waiting->Destroy();
		}
	}
	Pending.Reset();
	bSpawnerStopped = true;
}

void UTankLevelSetupSubsystem::BringBackSpawner()
{
	const ATankArenaDirector* Director = ATankArenaDirector::GetDirector(GetWorld());
	if (!bSpawnerStopped || !SpawnerClass || !Director || Director->GetPhase() == ETankArenaPhase::GameOver)
	{
		return;
	}
	bSpawnerStopped = false;
	LastWave = -1;
	bWaveRunning = false;
	AActor* Fresh = GetWorld()->SpawnActorDeferred<AActor>(SpawnerClass, SpawnerStart, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Fresh)
	{
		return;
	}
	for (const TPair<FName, FString>& Setting : SpawnerSettings)
	{
		if (const FProperty* Property = SpawnerClass->FindPropertyByName(Setting.Key))
		{
			Property->ImportText_InContainer(*Setting.Value, Fresh, Fresh, PPF_None);
		}
	}
	Fresh->FinishSpawning(SpawnerStart);
	Spawner = Fresh;
	UE_LOG(LogTankGame, Log, TEXT("%s starts over from its first wave"), *Fresh->GetName());
}

bool UTankLevelSetupSubsystem::CanPace(const AActor* LevelSpawner) const
{
	const UClass* Class = LevelSpawner ? LevelSpawner->GetClass() : nullptr;
	const UFunction* Event = Class ? Class->FindFunctionByName(SpawnerWaveOverEvent) : nullptr;
	return Event && Event->ParmsSize == 0 && FindFProperty<FBoolProperty>(Class, SpawnerActiveProperty)
		&& FindFProperty<FBoolProperty>(Class, SpawnerAllSentProperty) && Class->FindPropertyByName(SpawnerWaveProperty);
}

void UTankLevelSetupSubsystem::PaceSpawner()
{
	AActor* LevelSpawner = FindSpawner();
	ATankArenaDirector* Director = ATankArenaDirector::GetDirector(GetWorld());
	if (!Director || !CanPace(LevelSpawner) || !LevelSpawner->HasActorBegunPlay())
	{
		return;
	}
	const int32 Number = ReadIndex(LevelSpawner, SpawnerWaveProperty);
	if (Number != LastWave)
	{
		if (LastWave < 0)
		{
			FirstWave = Number;
			FirstWaveForce = ReadNumber(LevelSpawner, SpawnerForceProperty);
		}
		else if (FirstWaveForce > 0.0)
		{
			// Its own sum multiplies the last budget by the wave number: 10, 20, 60, 240, 1200...
			WriteNumber(LevelSpawner, SpawnerForceProperty, FirstWaveForce * (1.0 + Director->SpawnerWaveGrowth * (Number - FirstWave)));
		}
		LastWave = Number;
	}

	const bool bActive = ReadBool(LevelSpawner, SpawnerActiveProperty);
	UUserWidget* Hud = FindHud(LevelSpawner);
	if (bActive != bWaveRunning)
	{
		bWaveRunning = bActive;
		if (bActive)
		{
			// The next wave waits for this one, so there is nothing to count down.
			if (Hud)
			{
				WriteNumber(Hud, HudCountdownProperty, 0.0);
			}
			if (Director->HasExternalWaves())
			{
				Director->SetExternalWave(Number, 0.0f);
			}
		}
	}
	if (!bActive)
	{
		return;
	}
	// Its time limit would clear away enemies that are still fighting.
	if (const FTimerHandle* Limit = FindTimer(LevelSpawner, SpawnerTimerProperty); Limit && Limit->IsValid())
	{
		GetWorld()->GetTimerManager().PauseTimer(*Limit);
	}
	if (!ReadBool(LevelSpawner, SpawnerAllSentProperty) || Pending.Num() > 0 || Swaps.Num() > 0)
	{
		return;
	}
	UE_LOG(LogTankGame, Log, TEXT("Wave %d of %s cleared"), Number, *LevelSpawner->GetName());
	LevelSpawner->ProcessEvent(LevelSpawner->FindFunction(SpawnerWaveOverEvent), nullptr);
	// The pause it makes before the next wave.
	const int32 Next = ReadIndex(LevelSpawner, SpawnerWaveProperty);
	const float Pause = FMath::Clamp(Next * 5.0f, 5.0f, 120.0f);
	if (Hud)
	{
		WriteNumber(Hud, HudCountdownProperty, Pause);
	}
	if (Director->HasExternalWaves())
	{
		Director->SetExternalWave(Next, Pause);
	}
}

void UTankLevelSetupSubsystem::ReadSpawnerWave()
{
	UWorld* World = GetWorld();
	// Only for a spawner that does not call SetExternalWave itself.
	ATankArenaDirector* Director = FindSpawner() ? ATankArenaDirector::GetDirector(World) : nullptr;
	if (Director && Director->HasExternalWaves() && !Director->HasWaveReports() && Spawner->GetClass()->FindPropertyByName(SpawnerWaveProperty))
	{
		Director->SetExternalWaveNumber(ReadIndex(Spawner.Get(), SpawnerWaveProperty));
	}
}

void UTankLevelSetupSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (CVarLevelSetup.GetValueOnGameThread() == 0)
	{
		return;
	}
	BringBackSpawner();
	const ATankArenaDirector* Director = ATankArenaDirector::GetDirector(GetWorld());
	const int32 MaxAtOnce = (Director ? Director : GetDefault<ATankArenaDirector>())->MaxSpawnerEnemies;
	for (int32 Index = 0; Index < Pending.Num();)
	{
		AActor* Placeholder = Pending[Index].Get();
		if (!Placeholder)
		{
			Pending.RemoveAt(Index);
			continue;
		}
		if (Placeholder->HasActorBegunPlay())
		{
			TakeOver(Placeholder);
			if (Swaps.Num() < MaxAtOnce)
			{
				Pending.RemoveAt(Index);
				Replace(Placeholder);
				continue;
			}
		}
		++Index;
	}
	PaceSpawner();
	WaveTimer -= DeltaTime;
	if (WaveTimer <= 0.0f && SpawnerClass)
	{
		WaveTimer = 1.0f;
		BindPlayer();
		ReadSpawnerWave();
	}
}
