#include "Targeting/TankTargetingComponent.h"
#include "Targeting/TargetRegistrySubsystem.h"
#include "Targeting/TargetableComponent.h"
#include "Settings/TankSettingsSubsystem.h"
#include "Tank/TankDebug.h"
#include "Tank/TankVisionConeComponent.h"
#include "CollisionQueryParams.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

UTankTargetingComponent::UTankTargetingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the hull has moved.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

double UTankTargetingComponent::Now() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

void UTankTargetingComponent::BeginPlay()
{
	Super::BeginPlay();
	ResolveComponents();
	Vision = GetOwner()->FindComponentByClass<UTankVisionConeComponent>();
	AimRotation = GetSightTransform().GetRotation();

	if (UTankSettingsSubsystem* SettingsSubsystem = UTankSettingsSubsystem::Get(this))
	{
		Settings = SettingsSubsystem;
		bAimAssistEnabled = SettingsSubsystem->IsAimAssistEnabled();
		SettingsSubsystem->OnAimAssistChanged.AddDynamic(this, &UTankTargetingComponent::HandleAimAssistSettingChanged);
	}
	if (UTargetRegistrySubsystem* Registry = UTargetRegistrySubsystem::Get(this))
	{
		TargetRemovedHandle = Registry->OnTargetRemoved.AddUObject(this, &UTankTargetingComponent::HandleTargetRemoved);
	}
}

void UTankTargetingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UTankSettingsSubsystem* SettingsSubsystem = Settings.Get())
	{
		SettingsSubsystem->OnAimAssistChanged.RemoveDynamic(this, &UTankTargetingComponent::HandleAimAssistSettingChanged);
	}
	if (UTargetRegistrySubsystem* Registry = UTargetRegistrySubsystem::Get(this))
	{
		Registry->OnTargetRemoved.Remove(TargetRemovedHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void UTankTargetingComponent::ResolveComponents()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	auto FindByName = [Owner](FName Name) -> USceneComponent*
	{
		if (Name.IsNone())
		{
			return nullptr;
		}
		TArray<USceneComponent*> Components;
		Owner->GetComponents(Components);
		for (USceneComponent* Component : Components)
		{
			if (Component->GetFName() == Name)
			{
				return Component;
			}
		}
		return nullptr;
	};
	AimOriginComponent = FindByName(AimOriginComponentName);
	SightComponent = FindByName(SightComponentName);
	TurretComponent = FindByName(TurretComponentName);
	BarrelComponent = FindByName(BarrelComponentName);
}

FVector UTankTargetingComponent::GetAimOrigin() const
{
	if (AimOriginComponent)
	{
		return AimOriginComponent->GetComponentLocation();
	}
	return GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
}

FTransform UTankTargetingComponent::GetSightTransform() const
{
	if (SightComponent)
	{
		return SightComponent->GetComponentTransform();
	}
	const AActor* Owner = GetOwner();
	return Owner ? FTransform(Owner->GetActorQuat(), GetAimOrigin()) : FTransform::Identity;
}

void UTankTargetingComponent::SetAimInput(FVector2D Input)
{
	if (!FMath::IsFinite(Input.X) || !FMath::IsFinite(Input.Y))
	{
		Input = FVector2D::ZeroVector;
	}
	AimInput = FVector2D(FMath::Clamp(Input.X, -1.0, 1.0), FMath::Clamp(Input.Y, -1.0, 1.0));
}

void UTankTargetingComponent::HandleAimAssistSettingChanged(bool bEnabled)
{
	SetAimAssistEnabled(bEnabled);
}

void UTankTargetingComponent::SetAimAssistEnabled(bool bEnabled)
{
	if (bAimAssistEnabled == bEnabled)
	{
		return;
	}
	bAimAssistEnabled = bEnabled;
	if (!bAimAssistEnabled)
	{
		// Continue manual aim from the current crosshair.
		ClearTarget();
		LastDecision = TEXT("Aim assist disabled: manual aim");
	}
	else
	{
		NextAutoAcquireTime = Now();
		LastDecision = TEXT("Aim assist enabled");
	}
}

void UTankTargetingComponent::HandleTargetRemoved(UTargetableComponent* Target)
{
	if (Target && Target == CurrentTarget.Get())
	{
		SetTarget(nullptr, TEXT("Target removed"));
		if (bAimAssistEnabled)
		{
			TryAcquire(GetAcquireDirection(), TEXT("Re-acquired after target removed"));
		}
	}
}

void UTankTargetingComponent::ClearTarget()
{
	SyncManualAnglesToAim();
	SetTarget(nullptr, TEXT("Cleared"));
}

void UTankTargetingComponent::SetTarget(UTargetableComponent* NewTarget, const FString& Reason)
{
	UTargetableComponent* OldTarget = CurrentTarget.Get();
	if (OldTarget == NewTarget)
	{
		return;
	}
	CurrentTarget = NewTarget;
	IneligibleSince = -1.0;
	LastDecision = Reason;
	if (!NewTarget)
	{
		SyncManualAnglesToAim();
	}
	OnTargetChanged.Broadcast(OldTarget, NewTarget);
}

float UTankTargetingComponent::MeasureVisibility(const UTargetableComponent* Target, const FVector& Origin, const FVector& Location) const
{
	const UWorld* World = GetWorld();
	const AActor* TargetActor = Target ? Target->GetOwner() : nullptr;
	if (!World || !TargetActor)
	{
		return 0.0f;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TankTargetVisibility), false, GetOwner());
	TArray<AActor*> Attached;
	GetOwner()->GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);

	const FVector Right = FVector::CrossProduct(FVector::UpVector, (Location - Origin).GetSafeNormal()).GetSafeNormal();
	const FVector Samples[] = { Location, Location + Right * VisibilitySampleSpread, Location - Right * VisibilitySampleSpread };
	int32 Clear = 0;
	for (const FVector& Sample : Samples)
	{
		FHitResult Hit;
		const bool bBlocked = World->LineTraceSingleByChannel(Hit, Origin, Sample, ECC_Visibility, Params);
		if (!bBlocked || Hit.GetActor() == TargetActor)
		{
			++Clear;
		}
	}
	return static_cast<float>(Clear) / UE_ARRAY_COUNT(Samples);
}

void UTankTargetingComponent::BuildCandidates(const FVector& ReferenceDirection, TArray<FTargetCandidate>& Out) const
{
	Out.Reset();
	UTargetRegistrySubsystem* Registry = UTargetRegistrySubsystem::Get(this);
	if (!Registry)
	{
		return;
	}
	TArray<UTargetableComponent*> Targets;
	Registry->GetValidTargets(Targets);

	const FVector Origin = GetAimOrigin();
	const FVector SightForward = GetSightTransform().GetRotation().GetForwardVector();
	for (UTargetableComponent* Target : Targets)
	{
		if (Target->GetOwner() == GetOwner())
		{
			continue;
		}
		FTargetCandidate& Candidate = Out.AddDefaulted_GetRef();
		Candidate.Target = Target;
		Candidate.Location = Target->GetTargetLocation();
		Candidate.StableId = Target->GetUniqueID();
		Candidate.Visibility = Selection.MinimumTargetVisibility > 0.0f ? MeasureVisibility(Target, Origin, Candidate.Location) : 1.0f;
		UTargetSelectionMath::EvaluateCandidate(Candidate, Origin, ReferenceDirection, SightForward, Selection);
	}
}

FVector UTankTargetingComponent::GetReferenceDirection() const
{
	if (const UTargetableComponent* Target = CurrentTarget.Get())
	{
		return (Target->GetTargetLocation() - GetAimOrigin()).GetSafeNormal(UE_SMALL_NUMBER, GetAimDirection());
	}
	return GetAimDirection();
}

void UTankTargetingComponent::RefreshCandidates()
{
	TArray<FTargetCandidate> Candidates;
	BuildCandidates(GetReferenceDirection(), Candidates);
	LastCandidates = MoveTemp(Candidates);
}

bool UTankTargetingComponent::IsTargetEligible(const UTargetableComponent* Target) const
{
	const FTargetCandidate* Candidate = LastCandidates.FindByPredicate([Target](const FTargetCandidate& C) { return C.Target == Target; });
	return Candidate && Candidate->IsEligible();
}

bool UTankTargetingComponent::TryAcquire(const FVector& ReferenceDirection, const FString& Reason)
{
	TArray<FTargetCandidate> Candidates;
	BuildCandidates(ReferenceDirection, Candidates);
	const int32 Index = UTargetSelectionMath::SelectNearestToReference(Candidates, Selection);
	LastCandidates = Candidates;
	if (Index == INDEX_NONE)
	{
		return false;
	}
	SetTarget(Candidates[Index].Target, Reason);
	return true;
}

bool UTankTargetingComponent::RequestTargetSwitch(int32 Direction)
{
	if (!bAimAssistEnabled || Direction == 0)
	{
		return false;
	}
	const double Time = Now();
	const TCHAR* SideName = Direction > 0 ? TEXT("right") : TEXT("left");
	if (Time - LastSwitchTime < TargetSwitchCooldown)
	{
		LastDecision = FString::Printf(TEXT("Switch %s ignored (cooldown)"), SideName);
		return false;
	}

	TArray<FTargetCandidate> Candidates;
	BuildCandidates(GetReferenceDirection(), Candidates);
	const int32 Index = UTargetSelectionMath::SelectSwitchTarget(Candidates, Direction, CurrentTarget.Get(), Selection);
	LastCandidates = Candidates;
	if (Index == INDEX_NONE)
	{
		LastDecision = FString::Printf(TEXT("No eligible target to the %s"), SideName);
		return false;
	}
	LastSwitchTime = Time;
	// The stick wins until the player looks somewhere else.
	FVector Eye;
	FVector Look;
	if (GetLook(Eye, Look))
	{
		bStickHasLock = true;
		StickLook = GetSightTransform().InverseTransformVectorNoScale(Look);
	}
	SetTarget(Candidates[Index].Target, FString::Printf(TEXT("Switched %s (score %.1f, yaw %+.1f)"), SideName,
		FMath::Abs(Candidates[Index].YawOffset), Candidates[Index].YawOffset));
	return true;
}

void UTankTargetingComponent::MaintainCurrentTarget(double Time)
{
	UTargetableComponent* Target = CurrentTarget.Get();
	if (CurrentTarget.IsStale() || (Target && !Target->IsValidTarget()))
	{
		SetTarget(nullptr, TEXT("Target lost (destroyed or disabled)"));
		Target = nullptr;
		if (bAimAssistEnabled)
		{
			TryAcquire(GetAcquireDirection(), TEXT("Re-acquired after target lost"));
		}
		return;
	}
	if (!Target || Time < NextEligibilityCheckTime)
	{
		return;
	}
	// Drop the lock only after it has been invalid for a while.
	NextEligibilityCheckTime = Time + 0.1;
	FTargetCandidate Candidate;
	Candidate.Target = Target;
	Candidate.Location = Target->GetTargetLocation();
	Candidate.Visibility = Selection.MinimumTargetVisibility > 0.0f ? MeasureVisibility(Target, GetAimOrigin(), Candidate.Location) : 1.0f;
	UTargetSelectionMath::EvaluateCandidate(Candidate, GetAimOrigin(), GetAimDirection(), GetSightTransform().GetRotation().GetForwardVector(), Selection);
	if (Candidate.IsEligible())
	{
		IneligibleSince = -1.0;
		return;
	}
	if (IneligibleSince < 0.0)
	{
		IneligibleSince = Time;
	}
	else if (Time - IneligibleSince >= TargetSelectionSmoothing)
	{
		SetTarget(nullptr, FString::Printf(TEXT("Target no longer eligible (%s)"), *StaticEnum<ETargetRejectReason>()->GetNameStringByValue(static_cast<int64>(Candidate.RejectReason))));
		TryAcquire(GetAcquireDirection(), TEXT("Re-acquired after previous target became ineligible"));
	}
}

bool UTankTargetingComponent::GetLook(FVector& OutEye, FVector& OutDirection) const
{
	const UTankSettingsSubsystem* SettingsSubsystem = Settings.Get();
	return (!SettingsSubsystem || SettingsSubsystem->IsLookAimEnabled()) && Vision.IsValid() && Vision->GetGaze(OutEye, OutDirection);
}

bool UTankTargetingComponent::IsLookAimActive() const
{
	FVector Eye;
	FVector Look;
	return bAimAssistEnabled && GetLook(Eye, Look);
}

FVector UTankTargetingComponent::GetAcquireDirection() const
{
	FVector Eye;
	FVector Look;
	return !bStickHasLock && GetLook(Eye, Look) ? Look : GetAimDirection();
}

void UTankTargetingComponent::UpdateLook(double Time)
{
	FVector Eye;
	FVector Look;
	if (!GetLook(Eye, Look))
	{
		LookedAt = nullptr;
		bStickHasLock = false;
		return;
	}
	auto AngleTo = [](const FVector& A, const FVector& B)
	{
		return static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(A, B), -1.0, 1.0))));
	};
	if (bStickHasLock)
	{
		// Measured from the hull: the tank turning under the player is not the player looking away.
		if (AngleTo(GetSightTransform().InverseTransformVectorNoScale(Look), StickLook) < LookResumeAngle)
		{
			LookedAt = nullptr;
			return;
		}
		bStickHasLock = false;
	}

	UTargetableComponent* Best = nullptr;
	float BestAngle = LookAngle;
	float CurrentAngle = 180.0f;
	for (const FTargetCandidate& Candidate : LastCandidates)
	{
		if (!IsValid(Candidate.Target) || !Candidate.Target->IsValidTarget() || !Candidate.IsEligible())
		{
			continue;
		}
		const float Angle = AngleTo((Candidate.Target->GetTargetLocation() - Eye).GetSafeNormal(), Look);
		CurrentAngle = Candidate.Target == CurrentTarget.Get() ? Angle : CurrentAngle;
		if (Angle <= BestAngle)
		{
			BestAngle = Angle;
			Best = Candidate.Target;
		}
	}
	if (!Best || Best == CurrentTarget.Get() || CurrentAngle - BestAngle < LookSwitchMargin)
	{
		LookedAt = nullptr;
		return;
	}
	if (LookedAt.Get() != Best)
	{
		LookedAt = Best;
		LookedAtSince = Time;
	}
	if (Time - LookedAtSince >= LookDwellTime)
	{
		LookedAt = nullptr;
		SetTarget(Best, TEXT("Looked at"));
	}
}

void UTankTargetingComponent::HandleSwitchInput(double Time)
{
	const float Magnitude = FMath::Abs(AimInput.X);
	if (Magnitude >= TargetSwitchDeadZone)
	{
		const int32 Direction = AimInput.X > 0.0 ? 1 : -1;
		if (!bSwitchHeld || Direction != HeldDirection)
		{
			// New push or reversal
			bSwitchHeld = true;
			HeldDirection = Direction;
			NextRepeatTime = Time + TargetSwitchRepeatDelay;
			RequestTargetSwitch(Direction);
		}
		else if (TargetSwitchRepeatInterval > 0.0f && Time >= NextRepeatTime)
		{
			// Held: repeat
			NextRepeatTime = Time + TargetSwitchRepeatInterval;
			RequestTargetSwitch(Direction);
		}
	}
	else if (Magnitude < TargetSwitchReleaseThreshold)
	{
		bSwitchHeld = false;
		HeldDirection = 0;
	}
}

void UTankTargetingComponent::UpdateManualAim(float DeltaTime)
{
	auto Shape = [this](double V) { return FMath::Abs(V) <= ManualAimDeadZone ? 0.0 : FMath::Sign(V) * (FMath::Abs(V) - ManualAimDeadZone) / (1.0 - ManualAimDeadZone); };
	ManualPitch = FMath::Clamp(ManualPitch + Shape(AimInput.Y) * ManualAimSpeed * DeltaTime, ManualPitchRange.X, ManualPitchRange.Y);
	// The stick can't run ahead of the turret: it stops a few degrees in front of the real gun.
	constexpr float MaxLead = 4.0f;
	const float Lead = FMath::FindDeltaAngleDegrees(TurretYaw, ManualYaw + Shape(AimInput.X) * ManualAimSpeed * DeltaTime);
	ManualYaw = FRotator::NormalizeAxis(TurretYaw + FMath::Clamp(Lead, -MaxLead, MaxLead));
	if (ManualYawLimit < 180.0f)
	{
		ManualYaw = FMath::Clamp(ManualYaw, -ManualYawLimit, ManualYawLimit);
	}
	ManualPitch = GunPitch + FMath::Clamp(ManualPitch - GunPitch, -MaxLead, MaxLead);
}

void UTankTargetingComponent::SyncManualAnglesToAim()
{
	float Yaw = 0.0f;
	float Pitch = 0.0f;
	UTargetSelectionMath::LocalYawPitch(GetSightTransform().GetRotation(), GetAimDirection(), Yaw, Pitch);
	ManualYaw = FMath::Clamp(Yaw, -ManualYawLimit, ManualYawLimit);
	ManualPitch = FMath::Clamp(Pitch, ManualPitchRange.X, ManualPitchRange.Y);
}

namespace
{
	/** Moves one turret axis like a motor: limited speed and acceleration, brakes in time so it doesn't overshoot. */
	float DriveAxis(float Current, float Error, float& Speed, float MaxSpeed, float Acceleration, float DeltaTime)
	{
		if (DeltaTime <= 0.0f)
		{
			return Current;
		}
		// Fastest speed from which we can still stop at the goal.
		const float BrakeSpeed = FMath::Sqrt(2.0f * Acceleration * FMath::Abs(Error));
		const float Wanted = FMath::Sign(Error) * FMath::Min(MaxSpeed, BrakeSpeed);
		const bool bBraking = FMath::Abs(Wanted) < FMath::Abs(Speed) && FMath::Sign(Wanted) == FMath::Sign(Speed);
		Speed = bBraking ? Wanted : FMath::FInterpConstantTo(Speed, Wanted, DeltaTime, Acceleration);

		const float Step = Speed * DeltaTime;
		if (FMath::Abs(Step) >= FMath::Abs(Error) && FMath::Sign(Step) == FMath::Sign(Error))
		{
			Speed = 0.0f;
			return Current + Error;
		}
		return Current + Step;
	}
}

void UTankTargetingComponent::UpdateAim(float DeltaTime)
{
	const FTransform Sight = GetSightTransform();
	const FQuat ManualRotation = Sight.GetRotation() * FRotator(ManualPitch, ManualYaw, 0.0f).Quaternion();
	FQuat Desired = ManualRotation;

	if (const UTargetableComponent* Target = CurrentTarget.Get())
	{
		const FVector ToTarget = Target->GetTargetLocation() - GetAimOrigin();
		if (!ToTarget.IsNearlyZero())
		{
			const FQuat TargetRotation = FRotationMatrix::MakeFromXZ(ToTarget, FVector::UpVector).ToQuat();
			Desired = FQuat::Slerp(ManualRotation, TargetRotation, TargetLockStrength);
		}
	}

	// Turret turns at its own speed; sight and shot follow the gun.
	float GoalYaw = 0.0f;
	float GoalPitch = 0.0f;
	UTargetSelectionMath::LocalYawPitch(Sight.GetRotation(), Desired.GetForwardVector(), GoalYaw, GoalPitch);
	GoalPitch = FMath::Clamp(GoalPitch, ManualPitchRange.X, ManualPitchRange.Y);

	TurretYaw = FRotator::NormalizeAxis(DriveAxis(TurretYaw, FMath::FindDeltaAngleDegrees(TurretYaw, GoalYaw), TurretYawSpeed,
		TurretTraverseSpeed, TurretTraverseAcceleration, DeltaTime));
	GunPitch = DriveAxis(GunPitch, GoalPitch - GunPitch, GunPitchSpeed, GunElevationSpeed, GunElevationAcceleration, DeltaTime);

	FQuat Next = Sight.GetRotation() * FRotator(GunPitch, TurretYaw, 0.0f).Quaternion();
	Next.Normalize();
	AimRotation = Next.ContainsNaN() ? Desired : Next;
	// Only where the gun points counts; on a slope it is also rolled against the horizon.
	AimError = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(AimRotation.GetForwardVector(), Desired.GetForwardVector()), -1.0, 1.0)));
}

void UTankTargetingComponent::UpdateTurretVisuals() const
{
	const FVector Aim = GetAimDirection();
	float Yaw = 0.0f;
	float Pitch = 0.0f;
	if (TurretComponent)
	{
		// Turn in the hull's own plane, so the turret stays seated when the tank leans.
		const USceneComponent* Parent = TurretComponent->GetAttachParent();
		UTargetSelectionMath::LocalYawPitch(Parent ? Parent->GetComponentQuat() : GetOwner()->GetActorQuat(), Aim, Yaw, Pitch);
		FRotator TurretRotation = TurretComponent->GetRelativeRotation();
		TurretRotation.Yaw = Yaw;
		TurretComponent->SetRelativeRotation(TurretRotation);
	}
	if (BarrelComponent)
	{
		const USceneComponent* Parent = BarrelComponent->GetAttachParent();
		UTargetSelectionMath::LocalYawPitch(Parent ? Parent->GetComponentQuat() : GetOwner()->GetActorQuat(), Aim, Yaw, Pitch);
		BarrelComponent->SetRelativeRotation(FRotator(Pitch, 0.0f, 0.0f));
	}
}

void UTankTargetingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const double Time = Now();

	if (bAimAssistEnabled)
	{
		MaintainCurrentTarget(Time);
		if (CurrentTarget.IsValid())
		{
			HandleSwitchInput(Time);
			UpdateLook(Time);
		}
		else
		{
			// No lock: aim manually.
			bSwitchHeld = false;
			UpdateManualAim(DeltaTime);

			// Idle: drift back to the front.
			const bool bStickIdle = AimInput.IsNearlyZero(ManualAimDeadZone);
			IdleSince = bStickIdle ? (IdleSince < 0.0 ? Time : IdleSince) : -1.0;
			LastManualAimTime = bStickIdle ? LastManualAimTime : Time;
			if (AimRecenterDelay > 0.0f && IdleSince >= 0.0 && Time - IdleSince >= AimRecenterDelay)
			{
				ManualYaw = FMath::FixedTurn(ManualYaw, 0.0f, AimRecenterSpeed * DeltaTime);
				ManualPitch = FMath::FixedTurn(ManualPitch, 0.0f, AimRecenterSpeed * DeltaTime);
			}

			// No auto lock while the player is aiming.
			const bool bHandsOff = Time - LastManualAimTime >= AutoAcquireAfterManualDelay;
			if (bAutoAcquire && bHandsOff && Time >= NextAutoAcquireTime)
			{
				NextAutoAcquireTime = Time + AutoAcquireInterval;
				TryAcquire(GetAcquireDirection(), TEXT("Acquired"));
			}
		}
	}
	else
	{
		if (CurrentTarget.IsValid())
		{
			ClearTarget();
		}
		UpdateManualAim(DeltaTime);
	}

	UpdateAim(DeltaTime);
	if (CurrentTarget.IsValid())
	{
		// Keep manual angles in sync with the lock.
		SyncManualAnglesToAim();
	}
	UpdateTurretVisuals();

	// Refresh eligibility for the display.
	if (Time >= NextCandidateRefreshTime)
	{
		NextCandidateRefreshTime = Time + CandidateRefreshInterval;
		RefreshCandidates();
	}

	if (TankDebug::IsTargetingDebugEnabled(bDebugDraw))
	{
		DrawDebug();
	}
}

void UTankTargetingComponent::DrawDebug() const
{
	UWorld* World = GetWorld();
	const FVector Origin = GetAimOrigin();
	DrawDebugLine(World, Origin, Origin + GetAimDirection() * 3000.0, bAimAssistEnabled ? FColor::Yellow : FColor::White, false, -1.0f, 0, 2.0f);

	for (const FTargetCandidate& Candidate : LastCandidates)
	{
		if (!Candidate.Target)
		{
			continue;
		}
		const bool bCurrent = Candidate.Target == CurrentTarget.Get();
		const FColor Color = bCurrent ? FColor::Red : (Candidate.IsEligible() ? FColor::Yellow : FColor(90, 90, 90));
		DrawDebugSphere(World, Candidate.Location, bCurrent ? 90.0f : 60.0f, 12, Color, false, -1.0f, 0, bCurrent ? 4.0f : 1.5f);
		const FString Label = FString::Printf(TEXT("%s\nyaw %+.1f pitch %+.1f\n%.0f m vis %.2f\n%s"),
			*Candidate.Target->GetTargetDisplayName().ToString(), Candidate.YawOffset, Candidate.PitchOffset, Candidate.Distance / 100.0f,
			Candidate.Visibility, *StaticEnum<ETargetRejectReason>()->GetNameStringByValue(static_cast<int64>(Candidate.RejectReason)));
		DrawDebugString(World, Candidate.Location + FVector(0.0, 0.0, 150.0), Label, nullptr, Color, 0.0f, false, 1.0f);
	}
	const FString Status = FString::Printf(TEXT("AimAssist %s  Target %s\nInput (%.2f, %.2f)  %s"),
		bAimAssistEnabled ? TEXT("ON") : TEXT("OFF"),
		CurrentTarget.IsValid() ? *CurrentTarget->GetTargetDisplayName().ToString() : TEXT("none"),
		AimInput.X, AimInput.Y, *LastDecision);
	DrawDebugString(World, Origin + FVector(0.0, 0.0, 120.0), Status, nullptr, FColor::White, 0.0f, false, 1.1f);
}
