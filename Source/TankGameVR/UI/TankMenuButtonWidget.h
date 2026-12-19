#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateTypes.h"
#include "TankMenuButtonWidget.generated.h"

class UButton;
class UTextBlock;

// One setting in the in-game menu: a button that says what it is set to. Click = next value.
UCLASS(Abstract)
class TANKGAMEVR_API UTankMenuButtonWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Button", meta = (ClampMin = "8", ClampMax = "96"))
	int32 FontSize = 24;

	/** Use the style below (to match the menu) instead of the default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Button|Style")
	bool bUseCustomStyle = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Button|Style", meta = (EditCondition = "bUseCustomStyle"))
	FButtonStyle ButtonStyle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Button|Style", meta = (EditCondition = "bUseCustomStyle"))
	FSlateFontInfo LabelFont;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Button|Style", meta = (EditCondition = "bUseCustomStyle"))
	FSlateColor LabelColor = FSlateColor(FLinearColor::White);

	/** Same as a click. */
	UFUNCTION(BlueprintCallable, Category = "Menu Button")
	virtual void Toggle() {}

	UFUNCTION(BlueprintPure, Category = "Menu Button")
	virtual FText GetLabel() const { return FText::GetEmpty(); }

	virtual bool Initialize() override;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, Category = "Menu Button", meta = (BindWidgetOptional))
	TObjectPtr<UButton> ToggleButton;

	UPROPERTY(BlueprintReadOnly, Category = "Menu Button", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

private:
	UFUNCTION()
	void HandleClicked();

	UFUNCTION()
	void RefreshLabel();
};
