#pragma once
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class UPilotMenu;
class SScrollBox;

struct FPilotMenuRow
{
    FString Label;
    // Heading drawn above the row.
    FString Section;
    TFunction<FString()> Value;
    TFunction<void(int32)> Adjust;
    TFunction<void()> Confirm;
    // Set for numeric options, which also get a draggable slider.
    int32 Option=-1;
    // Shown greyed out and skipped by navigation.
    bool bComingSoon=false;
};

// Draws the top of the menu stack, or the current modal, and handles all of its input.
class SPilotMenu : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SPilotMenu) {}
        SLATE_ARGUMENT(TWeakObjectPtr<UPilotMenu>, Owner)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    void Rebuild();
    virtual bool SupportsKeyboardFocus() const override {return true;}
    virtual void Tick(const FGeometry& Geometry,const double Time,const float Delta) override;
    virtual FReply OnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override;
    virtual FReply OnKeyUp(const FGeometry& Geometry,const FKeyEvent& Event) override {return FReply::Handled();}
    virtual FReply OnPreviewMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event) override;
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event) override {return FReply::Handled();}
    virtual FReply OnMouseWheel(const FGeometry& Geometry,const FPointerEvent& Event) override {return FReply::Handled();}

private:
    void BuildRows(FName Screen);
    void Move(int32 Step);
    void Activate(int32 Index);
    void Scroll();
    TSharedRef<SWidget> Panel();
    TSharedRef<SWidget> ModalPanel();
    TSharedRef<SWidget> Button(const FString& Text,TFunction<bool()> Focused,TFunction<void()> Hover,TFunction<void()> Click);

    TWeakObjectPtr<UPilotMenu> Owner;
    TArray<FPilotMenuRow> Rows;
    TArray<TSharedPtr<SWidget>> RowWidgets;
    TSharedPtr<SScrollBox> List;
};
