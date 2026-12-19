#include "UI/TankMenuButtonWidget.h"
#include "Settings/TankSettingsSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

bool UTankMenuButtonWidget::Initialize()
{
	const bool bResult = Super::Initialize();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		ToggleButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ToggleButton"));
		Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Label"));
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = FontSize;
		Label->SetFont(Font);
		Label->SetJustification(ETextJustify::Center);
		ToggleButton->AddChild(Label);
		WidgetTree->RootWidget = ToggleButton;
	}
	if (bUseCustomStyle && ToggleButton && Label)
	{
		ToggleButton->SetStyle(ButtonStyle);
		Label->SetFont(LabelFont);
		Label->SetColorAndOpacity(LabelColor);
	}
	return bResult;
}

// Also runs in the designer, so the button shows its text there.
void UTankMenuButtonWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	RefreshLabel();
}

void UTankMenuButtonWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (ToggleButton)
	{
		ToggleButton->OnClicked.AddUniqueDynamic(this, &UTankMenuButtonWidget::HandleClicked);
	}
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this))
	{
		Settings->OnSettingsChanged.AddUniqueDynamic(this, &UTankMenuButtonWidget::RefreshLabel);
	}
	RefreshLabel();
}

void UTankMenuButtonWidget::NativeDestruct()
{
	if (UTankSettingsSubsystem* Settings = UTankSettingsSubsystem::Get(this))
	{
		Settings->OnSettingsChanged.RemoveDynamic(this, &UTankMenuButtonWidget::RefreshLabel);
	}
	Super::NativeDestruct();
}

void UTankMenuButtonWidget::HandleClicked()
{
	Toggle();
	RefreshLabel();
}

void UTankMenuButtonWidget::RefreshLabel()
{
	if (Label)
	{
		Label->SetText(GetLabel());
	}
}
