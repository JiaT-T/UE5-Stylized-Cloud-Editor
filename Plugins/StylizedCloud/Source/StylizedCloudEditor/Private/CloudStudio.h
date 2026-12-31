#pragma once

#include "CloudViewport.h"
#include "Widgets/SWindow.h"

class SCloudStudio final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SCloudStudio) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&);
    virtual void Tick(const FGeometry&,double,float) override;
    virtual FReply OnPreviewKeyDown(const FGeometry&,const FKeyEvent&) override;
    virtual bool SupportsKeyboardFocus() const override { return true; }
    void Close();
    TSharedPtr<SWidget> Control(FName Name) const;
    TSharedPtr<SCloudPad> Pad;
    TSharedRef<FCloudSession> Model=MakeShared<FCloudSession>();

private:
    void SelectLayer(bool bNext);
    void RebuildRows();
    TSharedRef<SWidget> Action(FName Name,FString Label,TFunction<void()> Run,
        TFunction<bool()> Active={},TFunction<bool()> CanRun={});
    TSharedRef<SWidget> Slider(FName Name,FString Label,float& Field,float Low,float High);
    TSharedRef<SWidget> SidePanel();
    TSharedRef<SWidget> Bar();
    TSharedRef<SWidget> BandPanel();
    TSharedRef<SWidget> BandSlider(FName Name,FString Title,EBandField Field,float Low,float High);
    void CleanView();
    EVisibility ToolsVisible() const;
    TSharedPtr<SVerticalBox> Rows;
    TMap<FName,TWeakPtr<SWidget>> Controls;
    FSlateBrush Mask;
    FString LastList;
    uint64 Revision=0;
};

namespace CloudStudio
{
    void Install();
    void Remove();
    TSharedPtr<SCloudStudio> Open(bool bTest=false);
}
