#include "UI/CockpitDisplayWidget.h"
#include "Cockpit/CockpitRadioComponent.h"
#include "Targeting/TankTargetingComponent.h"
#include "Targeting/TargetRegistrySubsystem.h"
#include "Targeting/TargetableComponent.h"
#include "Targeting/TargetSelectionMath.h"
#include "Weapons/TankBreechComponent.h"
#include "Cockpit/CockpitFireComponent.h"
#include "Cockpit/CockpitSmokeLauncherComponent.h"
#include "Combat/TankDamageReactionComponent.h"
#include "Combat/TankDamageTypes.h"
#include "Combat/TankGroundFire.h"
#include "Weapons/TankCannonComponent.h"
#include "Combat/TankHealthComponent.h"
#include "Enemies/TankEnemy.h"
#include "Game/TankArenaDirector.h"
#include "Tank/TankVehicle.h"
#include "EngineUtils.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"
#include "Engine/Texture.h"

namespace
{
	const FVector2D CrosshairSize(96.0, 96.0);
	const FVector2D SelectedMarkerSize(120.0, 120.0);
	const FVector2D MarkerSize(64.0, 64.0);
}

bool UCockpitDisplayWidget::Initialize()
{
	const bool bResult = Super::Initialize();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	return bResult;
}

UBorder* UCockpitDisplayWidget::MakeRing(const FLinearColor& Color, float Thickness, bool bCircle)
{
	UBorder* Ring = WidgetTree->ConstructWidget<UBorder>();
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(FLinearColor::Transparent);
	Brush.OutlineSettings.Width = Thickness;
	Brush.OutlineSettings.Color = FSlateColor(Color);
	Brush.OutlineSettings.RoundingType = bCircle ? ESlateBrushRoundingType::HalfHeightRadius : ESlateBrushRoundingType::FixedRadius;
	Brush.OutlineSettings.CornerRadii = FVector4(6.0, 6.0, 6.0, 6.0);
	Ring->SetBrush(Brush);
	return Ring;
}

void UCockpitDisplayWidget::SetRingColor(UBorder* Ring, const FLinearColor& Color) const
{
	if (Ring && !Ring->Background.OutlineSettings.Color.GetSpecifiedColor().Equals(Color))
	{
		FSlateBrush Brush = Ring->Background;
		Brush.OutlineSettings.Color = FSlateColor(Color);
		Ring->SetBrush(Brush);
	}
}

UTextBlock* UCockpitDisplayWidget::MakeText(int32 Size)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = Size;
	Text->SetFont(Font);
	Text->SetColorAndOpacity(FSlateColor(IdleColor));
	return Text;
}

void UCockpitDisplayWidget::BuildDefaultLayout()
{
	Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas"));
	WidgetTree->RootWidget = Canvas;

	UBorder* Background = WidgetTree->ConstructWidget<UBorder>();
	Background->SetBrushColor(FLinearColor(0.01f, 0.03f, 0.02f, 0.95f));
	UCanvasPanelSlot* BackgroundSlot = Canvas->AddChildToCanvas(Background);
	BackgroundSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	BackgroundSlot->SetOffsets(FMargin(0.0f));

	// The periscope picture, under everything else; only the Camera page shows it.
	CameraImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("CameraImage"));
	UCanvasPanelSlot* CameraSlot = Canvas->AddChildToCanvas(CameraImage);
	CameraSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	CameraSlot->SetOffsets(FMargin(0.0f));
	CameraImage->SetVisibility(ESlateVisibility::Collapsed);

	// Fixed boresight (hull forward).
	Boresight = MakeRing(InactiveColor, 2.0f, false);
	UCanvasPanelSlot* BoresightSlot = Canvas->AddChildToCanvas(Boresight);
	BoresightSlot->SetSize(FVector2D(24.0, 24.0));
	BoresightSlot->SetPosition(DisplaySize * 0.5 - FVector2D(12.0, 12.0));

	for (int32 Index = 0; Index < MaxTargetMarkers; ++Index)
	{
		UBorder* Marker = MakeRing(SelectableColor, 4.0f, false);
		Canvas->AddChildToCanvas(Marker)->SetSize(MarkerSize);
		Marker->SetVisibility(ESlateVisibility::Collapsed);
		Markers.Add(Marker);
	}

	Crosshair = MakeRing(IdleColor, 6.0f, true);
	Canvas->AddChildToCanvas(Crosshair)->SetSize(CrosshairSize);

	StatusText = MakeText(30);
	UCanvasPanelSlot* StatusSlot = Canvas->AddChildToCanvas(StatusText);
	// Bottom left, above the target line: the gun line needs the whole top row.
	StatusSlot->SetAnchors(FAnchors(0.0f, 1.0f));
	StatusSlot->SetAlignment(FVector2D(0.0, 1.0));
	StatusSlot->SetPosition(FVector2D(28.0, -112.0));
	StatusSlot->SetAutoSize(true);

	TargetText = MakeText(34);
	UCanvasPanelSlot* TargetSlot = Canvas->AddChildToCanvas(TargetText);
	TargetSlot->SetPosition(FVector2D(28.0, DisplaySize.Y - 70.0));
	TargetSlot->SetAutoSize(true);

	// Gun state, top right.
	GunText = MakeText(30);
	UCanvasPanelSlot* GunSlot = Canvas->AddChildToCanvas(GunText);
	GunSlot->SetAnchors(FAnchors(1.0f, 0.0f));
	GunSlot->SetAlignment(FVector2D(1.0, 0.0));
	GunSlot->SetPosition(FVector2D(-28.0, 20.0));
	GunSlot->SetAutoSize(true);

	// Rack and smoke under the gun line.
	AmmoText = MakeText(26);
	UCanvasPanelSlot* AmmoSlot = Canvas->AddChildToCanvas(AmmoText);
	AmmoSlot->SetAnchors(FAnchors(1.0f, 0.0f));
	AmmoSlot->SetAlignment(FVector2D(1.0, 0.0));
	AmmoSlot->SetPosition(FVector2D(-28.0, 60.0));
	AmmoSlot->SetAutoSize(true);

	HullText = MakeText(30);
	UCanvasPanelSlot* HullSlot = Canvas->AddChildToCanvas(HullText);
	HullSlot->SetPosition(FVector2D(28.0, 60.0));
	HullSlot->SetAutoSize(true);

	// Wave and score, bottom right.
	ArenaText = MakeText(26);
	UCanvasPanelSlot* ArenaSlot = Canvas->AddChildToCanvas(ArenaText);
	ArenaSlot->SetAnchors(FAnchors(1.0f, 1.0f));
	ArenaSlot->SetAlignment(FVector2D(1.0, 1.0));
	ArenaSlot->SetPosition(FVector2D(-28.0, -112.0));
	ArenaSlot->SetAutoSize(true);

	// Big warning line in the upper middle.
	WarningText = MakeText(34);
	WarningText->SetJustification(ETextJustify::Center);
	UCanvasPanelSlot* WarningSlot = Canvas->AddChildToCanvas(WarningText);
	WarningSlot->SetAnchors(FAnchors(0.5f, 0.0f));
	WarningSlot->SetAlignment(FVector2D(0.5, 0.0));
	WarningSlot->SetPosition(FVector2D(0.0, 120.0));
	WarningSlot->SetAutoSize(true);

	HitFrame = MakeRing(LockedColor, 14.0f, false);
	UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(HitFrame);
	FrameSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	FrameSlot->SetOffsets(FMargin(4.0f));
	HitFrame->SetRenderOpacity(0.0f);
}

void UCockpitDisplayWidget::PlaceLine(UTextBlock* Text, const FVector2D& UV, int32 FontSize) const
{
	if (!Text)
	{
		return;
	}
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = FontSize;
	Text->SetFont(Font);
	Text->SetJustification(ETextJustify::Center);
	if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Text->Slot))
	{
		CanvasSlot->SetAnchors(FAnchors(UV.X, UV.Y));
		CanvasSlot->SetAlignment(FVector2D(0.5, 0.5));
		CanvasSlot->SetPosition(FVector2D::ZeroVector);
		CanvasSlot->SetAutoSize(true);
	}
	FitLine(Text);
}

void UCockpitDisplayWidget::SetLine(UTextBlock* Text, const FString& Line) const
{
	if (Text)
	{
		Text->SetText(FText::FromString(Line));
		FitLine(Text);
	}
}

void UCockpitDisplayWidget::FitLine(UTextBlock* Text) const
{
	// "ARMORED CAR  25 m  LAYING GUN..." is wider than the small sight screen at its big size.
	float Scale = 1.0f;
	if (Text && Page != ECockpitDisplayPage::Full && FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
	{
		const float Width = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text->GetText().ToString(), Text->GetFont()).X;
		const float Room = static_cast<float>(DisplaySize.X) - 2.0f * 48.0f;
		if (Width > Room && Room > 0.0f)
		{
			Scale = Room / Width;
		}
	}
	if (Text && !FMath::IsNearlyEqual(Text->GetRenderTransform().Scale.X, Scale, 0.01f))
	{
		Text->SetRenderScale(FVector2D(Scale));
	}
}

void UCockpitDisplayWidget::SetPage(ECockpitDisplayPage InPage)
{
	Page = InPage;
	if (Page == ECockpitDisplayPage::Full)
	{
		return;
	}
	const bool bSight = Page == ECockpitDisplayPage::Sight;
	const bool bCamera = Page == ECockpitDisplayPage::Camera;
	auto Show = [](UWidget* Widget, bool bShow)
	{
		if (Widget)
		{
			Widget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	};
	Show(CameraImage, bCamera);
	Show(Boresight, bSight || bCamera);
	Show(Crosshair, bSight);
	for (UBorder* Marker : Markers)
	{
		Show(Marker, false);
	}
	Show(StatusText, bSight);
	Show(TargetText, bSight);
	Show(GunText, Page == ECockpitDisplayPage::Gun || bCamera);
	Show(AmmoText, Page == ECockpitDisplayPage::Status || Page == ECockpitDisplayPage::Gun);
	Show(HullText, Page == ECockpitDisplayPage::Status);
	Show(ArenaText, Page == ECockpitDisplayPage::Arena);
	Show(WarningText, bSight || Page == ECockpitDisplayPage::Arena);

	// These screens sit further away than the old one did: bigger type, fewer lines.
	switch (Page)
	{
	case ECockpitDisplayPage::Sight:
		PlaceCentered(Boresight, FVector2D(0.5, 0.5), FVector2D(24.0, 24.0));
		PlaceLine(WarningText, FVector2D(0.5, 0.14), 54);
		PlaceLine(StatusText, FVector2D(0.5, 0.68), 46);
		PlaceLine(TargetText, FVector2D(0.5, 0.86), 56);
		break;
	case ECockpitDisplayPage::Status:
		PlaceLine(HullText, FVector2D(0.5, 0.33), 84);
		PlaceLine(AmmoText, FVector2D(0.5, 0.72), 64);
		break;
	case ECockpitDisplayPage::Arena:
		PlaceLine(ArenaText, FVector2D(0.5, 0.34), 50);
		PlaceLine(WarningText, FVector2D(0.5, 0.74), 46);
		break;
	case ECockpitDisplayPage::Gun:
		PlaceLine(GunText, FVector2D(0.5, 0.38), 50);
		PlaceLine(AmmoText, FVector2D(0.5, 0.76), 44);
		break;
	case ECockpitDisplayPage::Camera:
		// Over a picture the thin hull mark gets lost: a bold ring in the text colour.
		if (Boresight)
		{
			FSlateBrush Bold = Boresight->Background;
			Bold.OutlineSettings.Width = 7.0f;
			Bold.OutlineSettings.Color = FSlateColor(IdleColor);
			Bold.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
			Boresight->SetBrush(Bold);
		}
		PlaceCentered(Boresight, FVector2D(0.5, 0.5), FVector2D(110.0, 110.0));
		PlaceLine(GunText, FVector2D(0.5, 0.92), 48);
		break;
	default:
		break;
	}
}

void UCockpitDisplayWidget::SetCameraFeed(UTexture* Feed)
{
	if (CameraImage)
	{
		CameraImage->SetBrushResourceObject(Feed);
		CameraImage->SetDesiredSizeOverride(DisplaySize);
	}
}

UTexture* UCockpitDisplayWidget::GetCameraFeed() const
{
	return CameraImage ? Cast<UTexture>(CameraImage->GetBrush().GetResourceObject()) : nullptr;
}

void UCockpitDisplayWidget::SetTank(ATankVehicle* InTank)
{
	Tank = InTank;
	UpdateTankLines();
}

void UCockpitDisplayWidget::UpdateTankLines()
{
	const ATankVehicle* Tank_ = Tank.Get();
	if (!Tank_)
	{
		return;
	}
	const UTankHealthComponent* Health = Tank_->GetHealth();
	const float Hull = Health ? Health->GetHealthFraction() : 1.0f;
	LastHullLine = FString::Printf(TEXT("HULL %d%%%s"), FMath::RoundToInt(Hull * 100.0f), Health && Health->IsRepairing() ? TEXT("  REPAIRING") : TEXT(""));

	const UTankBreechComponent* Breech_ = Tank_->GetBreech();
	const UCockpitSmokeLauncherComponent* Smoke = Tank_->GetSmokeLauncher();
	LastAmmoLine = FString::Printf(TEXT("AP %d  HE %d   %s"), Breech_ ? Breech_->CountAvailable(ETankRoundType::AP) : 0,
		Breech_ ? Breech_->CountAvailable(ETankRoundType::HE) : 0, Smoke ? *Smoke->GetStatusText() : TEXT(""));

	const ATankArenaDirector* Director = ATankArenaDirector::GetDirector(Tank_);
	LastArenaLine = Director ? Director->GetStatusLine() : FString();

	// Most urgent first.
	const float Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	const bool bBlink = FMath::Frac(Time * 2.5f) < 0.6f;
	float Threat = 0.0f;
	for (TActorIterator<ATankEnemy> It(GetWorld()); It; ++It)
	{
		if (It->EnemyType == ETankEnemyType::AntiTank)
		{
			Threat = FMath::Max(Threat, It->GetThreatTo(Tank_));
		}
	}
	bool bFire = false;
	for (const UCockpitFireComponent* Spot : Tank_->GetFireSpots())
	{
		bFire |= Spot && Spot->IsBurning();
	}
	const UTankDamageReactionComponent* Reaction = Tank_->GetDamageReaction();
	FLinearColor WarningColor = LockedColor;
	if (Tank_->IsDestroyed() || (Director && Director->GetPhase() == ETankArenaPhase::GameOver))
	{
		LastWarning = Director ? Director->GetMessage() : FString(TEXT("TANK DESTROYED"));
	}
	else if (Threat > 0.05f)
	{
		LastWarning = bBlink ? TEXT("AT GUN AIMING - MOVE OR SMOKE!") : TEXT(" ");
	}
	else if (ATankGroundFire::IsBurningAt(GetWorld(), Tank_->GetActorLocation()))
	{
		LastWarning = bBlink ? TEXT("BURNING GROUND - DRIVE OUT!") : TEXT(" ");
	}
	else if (bFire)
	{
		LastWarning = bBlink ? TEXT("FIRE! USE THE EXTINGUISHER") : TEXT(" ");
		WarningColor = SelectableColor;
	}
	else if (Reaction && Reaction->GetTimeSinceHit() < 1.5f && !Reaction->GetLastHitSide().IsEmpty())
	{
		LastWarning = FString::Printf(TEXT("HIT - %s"), *Reaction->GetLastHitSide());
	}
	else if (Tank_->GetRadio() && !Tank_->GetRadio()->GetTranscript().IsEmpty())
	{
		// Subtitle of what command just said.
		LastWarning = Tank_->GetRadio()->GetTranscript();
		WarningColor = ReadyColor;
	}
	else if (Tank_->GetRadio() && Tank_->GetRadio()->IsCalling())
	{
		LastWarning = bBlink ? TEXT("RADIO CALL - PICK UP THE HANDSET") : TEXT(" ");
		WarningColor = ReadyColor;
	}
	else if (Tank_->GetCannon() && Tank_->GetCannon()->GetTimeSinceShotReport() < 2.5f)
	{
		// What our last round did.
		LastWarning = Tank_->GetCannon()->GetShotReport();
		WarningColor = LastWarning.Contains(TEXT("WEAK")) || LastWarning.Contains(TEXT("MISSED")) ? SelectableColor : ReadyColor;
	}
	else
	{
		LastWarning = Director ? Director->GetMessage() : FString();
		WarningColor = IdleColor;
	}

	if (HullText)
	{
		SetLine(HullText, LastHullLine);
		HullText->SetColorAndOpacity(FSlateColor(Hull > 0.6f ? ReadyColor : (Hull > 0.3f ? SelectableColor : LockedColor)));
	}
	if (AmmoText)
	{
		SetLine(AmmoText, LastAmmoLine);
	}
	if (ArenaText)
	{
		SetLine(ArenaText, LastArenaLine);
	}
	if (WarningText)
	{
		SetLine(WarningText, LastWarning);
		WarningText->SetColorAndOpacity(FSlateColor(WarningColor));
	}
	if (HitFrame)
	{
		HitFrame->SetRenderOpacity(Reaction ? Reaction->GetHitFlash() : 0.0f);
	}
}

void UCockpitDisplayWidget::SetTargeting(UTankTargetingComponent* InTargeting)
{
	Targeting = InTargeting;
	UpdateDisplay();
}

void UCockpitDisplayWidget::SetBreech(UTankBreechComponent* InBreech)
{
	Breech = InBreech;
	UpdateGunLine();
}

void UCockpitDisplayWidget::UpdateGunLine()
{
	const UTankBreechComponent* Breech_ = Breech.Get();
	LastGunLine = Breech_ ? Breech_->GetStatusText() : FString();
	const bool bReady = Breech_ && Breech_->IsLoaded();
	bool bWeak = false;
	const UTargetableComponent* Target = Targeting.IsValid() ? Targeting->GetCurrentTarget() : nullptr;
	if (bReady && Target && Target->GetOwner())
	{
		// Say whether the loaded round suits the locked target's armour.
		if (const UTankHealthComponent* Armour = Target->GetOwner()->FindComponentByClass<UTankHealthComponent>())
		{
			const bool bHE = Breech_->GetLoadedRoundType() == ETankRoundType::HE;
			const TSubclassOf<UDamageType> Type = bHE ? TSubclassOf<UDamageType>(UTankDamageType_HE::StaticClass()) : TSubclassOf<UDamageType>(UTankDamageType_AP::StaticClass());
			bWeak = Armour->GetDamageMultiplier(Type) < 0.95f;
			LastGunLine += FString::Printf(TEXT("  %s VS %s"), bWeak ? TEXT("WEAK") : TEXT("GOOD"), *Target->GetTargetDisplayName().ToString().ToUpper());
		}
	}
	if (GunText)
	{
		SetLine(GunText, LastGunLine);
		GunText->SetColorAndOpacity(FSlateColor(bWeak ? LockedColor : (bReady ? ReadyColor : SelectableColor)));
	}
}

void UCockpitDisplayWidget::PlaceCentered(UWidget* Widget, const FVector2D& UV, const FVector2D& Size) const
{
	if (UCanvasPanelSlot* CanvasSlot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr)
	{
		CanvasSlot->SetSize(Size);
		CanvasSlot->SetPosition(UV * DisplaySize - Size * 0.5);
	}
}

void UCockpitDisplayWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UpdateDisplay();
}

void UCockpitDisplayWidget::UpdateDisplay()
{
	UpdateGunLine();
	UpdateTankLines();
	const UTankTargetingComponent* Targeting_ = Targeting.Get();
	if (!Targeting_)
	{
		LastStatus = TEXT("NO SIGNAL");
		LastTargetLine.Reset();
		if (StatusText)
		{
			SetLine(StatusText, LastStatus);
		}
		return;
	}

	const FTransform Sight = Targeting_->GetSightTransform();
	const float Aspect = static_cast<float>(DisplaySize.X / FMath::Max(DisplaySize.Y, 1.0));
	const UTargetableComponent* Current = Targeting_->GetCurrentTarget();
	const bool bAssist = Targeting_->IsAimAssistEnabled();

	// Crosshair follows the real (smoothed) aim direction, at the target's range: the gun sits above the sight,
	// so a point far away would show too low for a close target.
	const double AimRange = Current ? FMath::Max(500.0, FVector::Dist(Targeting_->GetAimOrigin(), Current->GetTargetLocation())) : 100000.0;
	bool bCrosshairOnScreen = false;
	UTankSightMath::ProjectToSight(Sight, SightFieldOfView, Aspect, Targeting_->GetAimOrigin() + Targeting_->GetAimDirection() * AimRange, CrosshairUV, bCrosshairOnScreen);
	PlaceCentered(Crosshair, CrosshairUV, CrosshairSize);
	// Yellow while the turret is still swinging onto the target, red once the gun is laid.
	const FLinearColor LockColor = Targeting_->IsOnTarget() ? LockedColor : SelectableColor;
	SetRingColor(Crosshair, Current ? LockColor : (bAssist ? IdleColor : ManualColor));

	TArray<UTargetableComponent*> Targets;
	if (UTargetRegistrySubsystem* Registry = UTargetRegistrySubsystem::Get(Targeting_))
	{
		Registry->GetValidTargets(Targets);
	}
	const FVector Origin = Targeting_->GetAimOrigin();
	int32 Used = 0;
	for (UTargetableComponent* Target : Targets)
	{
		if (Used >= Markers.Num() || Target->GetOwner() == Targeting_->GetOwner() || !ShowsSight())
		{
			continue;
		}
		FVector2D UV;
		bool bOnScreen = false;
		UTankSightMath::ProjectToSight(Sight, SightFieldOfView, Aspect, Target->GetTargetLocation(), UV, bOnScreen);

		const bool bSelected = Target == Current;
		FLinearColor Color = InactiveColor;
		if (bSelected)
		{
			Color = bOnScreen ? LockedColor : LockedColor * 0.6f;
		}
		else if (bAssist && bOnScreen && Targeting_->IsTargetEligible(Target))
		{
			Color = SelectableColor;
		}

		UBorder* Marker = Markers[Used++];
		Marker->SetVisibility(ESlateVisibility::HitTestInvisible);
		SetRingColor(Marker, Color);
		PlaceCentered(Marker, UV, bSelected ? SelectedMarkerSize : (bOnScreen ? MarkerSize : MarkerSize * 0.6));
	}
	for (int32 Index = Used; Index < Markers.Num(); ++Index)
	{
		Markers[Index]->SetVisibility(ESlateVisibility::Collapsed);
	}

	LastStatus = FString::Printf(TEXT("AIM ASSIST: %s"), bAssist ? (Targeting_->IsLookAimActive() ? TEXT("LOOK") : TEXT("ON")) : TEXT("OFF"));
	if (Current)
	{
		const float Meters = static_cast<float>(FVector::Dist(Origin, Current->GetTargetLocation()) / 100.0);
		LastTargetLine = FString::Printf(TEXT("%s  %.0f m%s"), *Current->GetTargetDisplayName().ToString(), Meters,
			Targeting_->IsOnTarget() ? TEXT("") : TEXT("  LAYING GUN..."));
	}
	else if (!bAssist)
	{
		LastTargetLine = TEXT("MANUAL AIM");
	}
	else
	{
		LastTargetLine = Targets.Num() > 0 ? TEXT("NO TARGET IN VIEW") : TEXT("NO TARGET");
	}
	if (StatusText)
	{
		SetLine(StatusText, LastStatus);
		StatusText->SetColorAndOpacity(FSlateColor(bAssist ? SelectableColor : ManualColor));
	}
	if (TargetText)
	{
		SetLine(TargetText, LastTargetLine);
		TargetText->SetColorAndOpacity(FSlateColor(Current ? LockedColor : IdleColor));
	}
}
