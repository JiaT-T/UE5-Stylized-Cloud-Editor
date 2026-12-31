#include "CloudStudio.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Engine/Texture2D.h"
#include "ToolMenus.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/AppStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace
{
const FLinearColor Panel(.019f,.029f,.042f);
const FLinearColor Button(.068f,.097f,.134f);
const FLinearColor Teal(.012f,.26f,.255f);
const FLinearColor Muted(.49f,.65f,.78f);

TSharedRef<SWidget> LabelText(FString Text,int32 Size=11,FLinearColor Color=FLinearColor::White)
{
    return SNew(STextBlock).Text(FText::FromString(Text))
        .Font(FCoreStyle::GetDefaultFontStyle("Regular",Size)).ColorAndOpacity(Color);
}

TSharedRef<SWidget> Box(TSharedRef<SWidget> Body,FMargin Pad=FMargin(12))
{
    return SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush"))
        .BorderBackgroundColor(Panel).Padding(Pad)[Body];
}
}

TSharedPtr<SWidget> SCloudStudio::Control(FName Name) const
{
    return Controls.FindRef(Name).Pin();
}

TSharedRef<SWidget> SCloudStudio::Action(FName Name,FString Label,TFunction<void()> Run,
    TFunction<bool()> Active,TFunction<bool()> CanRun)
{
    static const FButtonStyle Style=FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(FLinearColor(.76f,.76f,.76f),4.f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor::White,4.f,FLinearColor(2.f,2.f,2.f),1.f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(1.6f,1.6f,1.6f),4.f,FLinearColor(5.f,5.f,5.f),2.f))
        .SetNormalPadding(FMargin(2)).SetPressedPadding(FMargin(2,3,2,1));
    auto Item=SNew(SButton).ButtonStyle(&Style).HAlign(HAlign_Center).VAlign(VAlign_Center)
        .ContentPadding(FMargin(11,7)).IsFocusable(false)
        .IsEnabled_Lambda([this,CanRun,Name]{return !Model->bDragging &&
            (Name=="Layer" || Model->Ready()) && (!CanRun || CanRun());})
        .ButtonColorAndOpacity_Lambda([Active](){return FSlateColor(Active && Active() ? Teal : Button);})
        .OnClicked_Lambda([this,Run]()
        {
            Run();
            return FReply::Handled().SetUserFocus(Pad.ToSharedRef());
        })
        [LabelText(Label)];
    Controls.Add(Name,Item);
    return Item;
}

TSharedRef<SWidget> SCloudStudio::Slider(FName Name,FString Label,float& Field,float Low,float High)
{
    auto Item=SNew(SSlider).MinValue(Low).MaxValue(High)
        .Value_Lambda([&Field]{return Field;})
        .SliderHandleColor(FLinearColor(.18f,.9f,.78f))
        .OnValueChanged_Lambda([&Field](float V){Field=V;});
    Controls.Add(Name,Item);
    return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[LabelText(Label)]
            +SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).ColorAndOpacity(Muted)
                .Text_Lambda([&Field,High]{return FText::FromString(High>1 ?
                    FString::Printf(TEXT("%.0f m"),Field) : FString::Printf(TEXT("%.0f %%"),Field*100));})]
        ]
        +SVerticalBox::Slot().AutoHeight().Padding(0,3,0,9)[Item];
}

EVisibility SCloudStudio::ToolsVisible() const
{
    return Model->bClean ? EVisibility::Collapsed : EVisibility::Visible;
}

void SCloudStudio::CleanView()
{
    Model->Cancel();
    Model->bClean=!Model->bClean;
    Pad->Camera().Refresh();
}

TSharedRef<SWidget> SCloudStudio::BandSlider(FName Name,FString Title,EBandField Field,float Low,float High)
{
    auto Item=SNew(SSlider).MinValue(Low).MaxValue(High).IsFocusable(false)
        .Value_Lambda([this,Field]{return Model->BandValue(Field);})
        .SliderHandleColor(FLinearColor(.18f,.9f,.78f))
        .OnMouseCaptureBegin_Lambda([this]{Model->BeginParameter();})
        .OnValueChanged_Lambda([this,Field](float V){Model->SetParameter(Field,V);})
        .OnMouseCaptureEnd_Lambda([this]{if (Model->bParameter) Model->End();});
    Controls.Add(Name,Item);
    return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[LabelText(Title)]
            +SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).ColorAndOpacity(Muted)
                .Text_Lambda([this,Field]{
                    const float V=Model->BandValue(Field);
                    if (Field==EBandField::Seed) return FText::AsNumber(FMath::RoundToInt(V));
                    return FText::FromString(Field==EBandField::Width ? FString::Printf(TEXT("%.0f m"),V) :
                        FString::Printf(TEXT("%.0f %%"),V*100));
                })]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,2,0,7)[Item];
}

TSharedRef<SWidget> SCloudStudio::BandPanel()
{
    auto CanClose=[this]{ auto* G=Model->Selected(); return G && G->Ribbon.Points.Num()>=3; };
    return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,5)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)
            [Action("Nodes",TEXT("编辑点"),[this]{Model->Tool=ECloudTool::Ribbon;Model->bGrid=true;},
                [this]{return Model->Tool==ECloudTool::Ribbon;})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)
            [Action("Loop",TEXT("闭合"),[this]{Model->CloseLoop();},
                [this]{auto* G=Model->Selected();return G && G->Ribbon.bClosed;},CanClose)]
            +SHorizontalBox::Slot().FillWidth(1)
            [Action("Cut",TEXT("删点"),[this]{Model->RemoveKnot();})]]
        +SVerticalBox::Slot().AutoHeight().Padding(1,1,1,8)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
            [SNew(STextBlock).ColorAndOpacity(Muted).Text_Lambda([this]{
                const auto* G=Model->Selected();
                return FText::FromString(G ? FString::Printf(TEXT("%s   %d / %d"),G->Ribbon.bClosed ?
                    TEXT("环") : TEXT("开口"),Model->Knot+1,G->Ribbon.Points.Num()) : TEXT(""));
            })]
            +SHorizontalBox::Slot().AutoWidth()[Action("Next",TEXT("下一个点"),[this]{
                const auto* G=Model->Selected();
                if (G && G->IsRibbon()) Model->Knot=(Model->Knot+1)%G->Ribbon.Points.Num();
            })]]
        +SVerticalBox::Slot().AutoHeight()[BandSlider("Width",TEXT("本点宽度"),EBandField::Width,160,3200)]
        +SVerticalBox::Slot().AutoHeight()[BandSlider("Gain",TEXT("本点强度"),EBandField::Strength,.05f,1)]
        +SVerticalBox::Slot().AutoHeight()[BandSlider("Edge",TEXT("整带硬度"),EBandField::Edge,0,1)]
        +SVerticalBox::Slot().AutoHeight()[BandSlider("Seed",TEXT("细节种子"),EBandField::Seed,0,999)];
}

TSharedRef<SWidget> SCloudStudio::Bar()
{
    auto Row=SNew(SHorizontalBox);
    Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(6,0,18,0)
        [LabelText(TEXT("积云画布"),15)];
    auto Add=[&](FName Name,const TCHAR* Text,ECloudTool Mode)
    {
        Row->AddSlot().AutoWidth().Padding(2,0)
        [
            Action(Name,Text,[this,Mode]
                {
                    const auto* G=Model->Selected();
                    if (G && G->IsRibbon() && Mode==ECloudTool::Draw) Model->StartGroup();
                    Model->Tool=Mode;
                    Model->Message=Mode==ECloudTool::Erase ? TEXT("橡皮只作用于左侧选中的云团") :
                        (Model->Selection ? TEXT("在所选云团上继续绘制") : TEXT("左键画出新云团"));
                },
                [this,Mode]{return Model->Tool==Mode;})
        ];
    };
    Add("Draw",TEXT("画笔"),ECloudTool::Draw);
    Add("Erase",TEXT("橡皮"),ECloudTool::Erase);
    Add("Move",TEXT("选取 / 移动"),ECloudTool::Move);
    Add("Scale",TEXT("缩放"),ECloudTool::Scale);
    Row->AddSlot().FillWidth(1)[SNullWidget::NullWidget];
    Row->AddSlot().AutoWidth().Padding(2,0)
        [Action("Undo",TEXT("撤销"),[this]{Model->History(false);},{},[this]{return Model->CanHistory(false);})];
    Row->AddSlot().AutoWidth().Padding(2,0)
        [Action("Redo",TEXT("重做"),[this]{Model->History(true);},{},[this]{return Model->CanHistory(true);})];
    Row->AddSlot().AutoWidth().Padding(12,0,2,0)
        [Action("Edit",TEXT("斜视"),[this]{Pad->Preset(1);})];
    Row->AddSlot().AutoWidth().Padding(2,0)
        [Action("Top",TEXT("俯视"),[this]{Pad->Preset(2);})];
    Row->AddSlot().AutoWidth().Padding(2,0)
        [Action("Beauty",TEXT("侧看云体"),[this]{Pad->Preset(3);})];
    Row->AddSlot().AutoWidth().Padding(2,0)
        [Action("Grid",TEXT("网格"),[this]{Model->bGrid=!Model->bGrid;},[this]{return Model->bGrid;})];
    Row->AddSlot().AutoWidth().Padding(2,0)
        [Action("Preview",TEXT("体积预览"),[this]{Model->ShowPreview();},[this]{return Model->bShow;})];
    Row->AddSlot().AutoWidth().Padding(3,0)
        [Action("Clean",TEXT("净景 F"),[this]{CleanView();})];
    return Box(Row,FMargin(10,9));
}

TSharedRef<SWidget> SCloudStudio::SidePanel()
{
    auto Selected=[this]{return Model->Ready() && Model->Layer->Drawing.Find(Model->Selection);};
    auto IsBand=[this]{const auto* G=Model->Selected();return G && G->IsRibbon();};
    Mask.DrawAs=ESlateBrushDrawType::Image;
    Mask.ImageSize=FVector2f(190.f);
    return Box(SNew(SScrollBox)
        +SScrollBox::Slot().Padding(1,0,1,8)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)
            [Action("Ground",TEXT("地面"),[this]{Pad->Preset(4);})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)
            [Action("Rear",TEXT("背面"),[this]{Pad->Preset(5);})]
            +SHorizontalBox::Slot().FillWidth(1)
            [Action("High",TEXT("高空"),[this]{Pad->Preset(6);})]]
        +SScrollBox::Slot().Padding(1,0,1,10)
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
            [SNew(STextBlock).Text_Lambda([this]{
                return FText::FromString(Model->Ready() ? Model->Layer->GetActorLabel() : TEXT("未选择可绘云层"));})]
            +SHorizontalBox::Slot().AutoWidth()
            [Action("Layer",TEXT("选择云层"),[this]{SelectLayer(true);})]
        ]
        +SScrollBox::Slot().Padding(1,0,1,8)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)
            [Action("New",TEXT("＋ 云团"),[this]{Model->StartGroup();},[this]{return !Model->Selection && Model->Tool==ECloudTool::Draw;})]
            +SHorizontalBox::Slot().FillWidth(1)
            [Action("Band",TEXT("＋ 云带"),[this]{Model->StartRibbon();},[this]{return Model->Tool==ECloudTool::Ribbon && !Model->Selection;})]]
        +SScrollBox::Slot().Padding(1,0,1,8)
        [SNew(SBox).MaxDesiredHeight(136)[SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Rows,SVerticalBox)]]]
        +SScrollBox::Slot().Padding(1,0,1,12)
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)
            [Action("Toggle",TEXT("启用 / 禁用"),[this]{Model->Toggle();},{},Selected)]
            +SHorizontalBox::Slot().FillWidth(1)
            [Action("Delete",TEXT("删除元素"),[this]{Model->Delete();},{},Selected)]
        ]
        +SScrollBox::Slot().Padding(1,0,1,8)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)
            [Action("Up",TEXT("上移"),[this]{Model->Reorder(-1);},{},Selected)]
            +SHorizontalBox::Slot().FillWidth(1)
            [Action("Down",TEXT("下移"),[this]{Model->Reorder(1);},{},Selected)]]
        +SScrollBox::Slot().Padding(2,0)
        [SNew(SBox).Visibility_Lambda([IsBand]{return IsBand() ? EVisibility::Visible : EVisibility::Collapsed;})[BandPanel()]]
        +SScrollBox::Slot().Padding(2,0)
        [SNew(SVerticalBox).Visibility_Lambda([IsBand]{return IsBand() ? EVisibility::Collapsed : EVisibility::Visible;})
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[LabelText(TEXT("笔刷设置"),12,Muted)]
        +SVerticalBox::Slot().AutoHeight()[Slider("Radius",TEXT("半径"),Model->Radius,60,2000)]
        +SVerticalBox::Slot().AutoHeight()[Slider("Strength",TEXT("强度"),Model->Strength,.05f,1)]
        +SVerticalBox::Slot().AutoHeight()[Slider("Hardness",TEXT("硬度"),Model->Hardness,0,1)]]
        +SScrollBox::Slot().Padding(2,5,2,8)
        [LabelText(TEXT("顶视遮罩      +X ↑    +Y →"),11,Muted)]
        +SScrollBox::Slot().HAlign(HAlign_Center)
        [SNew(SBox).WidthOverride(190).HeightOverride(190)
            [SNew(SImage).Image(&Mask)
               .RenderTransformPivot(FVector2D(.5,.5))
               .RenderTransform(FSlateRenderTransform(FQuat2D(-HALF_PI)))]]
        +SScrollBox::Slot().HAlign(HAlign_Center).Padding(0,7)
        [SNew(STextBlock).ColorAndOpacity(Muted).Text_Lambda([this]{
            return FText::FromString(Model->Ready() ? FString::Printf(TEXT("%.1f km   /   1024²   /   %.2f m/px"),
                Model->Layer->WidthM()/1000,Model->Layer->WidthM()/1024) : TEXT("请打开 G2 或 G3_C"));})]
        +SScrollBox::Slot().Padding(2,6)
        [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Muted).Text(FText::FromString(
            TEXT("左键编辑   ·   右键环绕   ·   滚轮远近\nEsc 取消   ·   Ctrl Z / Y 撤销与重做\n云带  ·  左键放点，拖动圆点\nShift 插点   ·   F 切换净景")))],FMargin(15));
}

void SCloudStudio::Construct(const FArguments&)
{
    ChildSlot
    [
        SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility(this,&SCloudStudio::ToolsVisible)[Bar()]]
        +SVerticalBox::Slot().FillHeight(1)
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()
            [SNew(SBox).Visibility(this,&SCloudStudio::ToolsVisible).WidthOverride(280)[SidePanel()]]
            +SHorizontalBox::Slot().FillWidth(1)[SAssignNew(Pad,SCloudPad,Model)]
        ]
        +SVerticalBox::Slot().AutoHeight()
        [SNew(SBox).Visibility(this,&SCloudStudio::ToolsVisible)[Box(SNew(STextBlock).ColorAndOpacity(FLinearColor(.57f,.94f,.91f))
            .Text_Lambda([this]
            {
                if (!Model->Ready()) return FText::FromString(TEXT("请打开 G2 或 G3_C 地图，再选择云层。PIE 期间暂停编辑。"));
                FString Info=Model->Message;
                if (!Info.StartsWith(TEXT("未命中")) && Model->Tool==ECloudTool::Scale) Info=TEXT("在所选元素上按住左键，沿 +Y 拖动放大，反向缩小");
                if (!Info.StartsWith(TEXT("未命中")) && Model->Tool==ECloudTool::Move) Info=TEXT("左键拖动遮罩覆盖区域，重叠时可从列表选取元素");
                if (Model->Tool==ECloudTool::Erase && (!Model->Selection || (Model->Selected() && Model->Selected()->IsRibbon()))) Info=TEXT("请在左侧选择要擦除的云团");
                if (Model->Tool==ECloudTool::Ribbon && !Info.StartsWith(TEXT("未命中")))
                {
                    const auto* G=Model->Selected();
                    if (!Model->bGrid) Info=TEXT("打开网格以显示并编辑控制点");
                    else if (G && !G->bEnabled) Info=TEXT("请先启用云带");
                    else if (G && G->Ribbon.bClosed) Info=TEXT("已闭合   ·   拖动圆点   ·   Shift + 左键在所选点后插入   ·   再按闭合可打开");
                    else Info=TEXT("左键放点   ·   拖动圆点   ·   Shift + 左键在所选点后插入   ·   Backspace 删点   ·   F 净景");
                }
                if (Model->bDragging) Info=TEXT("松开提交  ·  Esc 取消");
                if (!Model->bShow) Info=TEXT("体积预览已关闭，遮罩仍可编辑");
                return FText::FromString(FString::Printf(TEXT("  工作平面 %.0f m    ·    网格 %.0f m      |      %s"),
                    Model->Layer->PlaneCm()*.01,Model->Layer->WidthM()/8,*Info));
            }),FMargin(8))]]
    ];
    SelectLayer(false);
}

void SCloudStudio::SelectLayer(bool bNext)
{
    if (!GEditor || GEditor->PlayWorld) return;
    TArray<APaintedCloudLayer*> Layers;
    if (UWorld* World=GEditor->GetEditorWorldContext().World())
        for (TActorIterator<APaintedCloudLayer> It(World); It; ++It) Layers.Add(*It);
    if (Layers.IsEmpty()) return;
    int32 Index=bNext ? Layers.Find(Model->Layer.Get())+1 : 0;
    Model->Attach(Layers[Index%Layers.Num()]);
    if (Model->Ready() && Model->Layer->Drawing.Groups.Num())
        Model->Select(Model->Layer->Drawing.Groups[0].Id);
    LastList.Reset();
    Pad->Preset(1);
}

void SCloudStudio::RebuildRows()
{
    Rows->ClearChildren();
    if (!Model->Ready() || Model->Current().Groups.IsEmpty())
        Rows->AddSlot().AutoHeight().Padding(6,6)[LabelText(TEXT("空白画布   ·   左键开始绘制"),10,Muted)];
    if (!Model->Ready()) return;
    for (const auto& G:Model->Current().Groups)
    {
        const int32 Id=G.Id;
        const FString Name=FString::Printf(TEXT("%s %02d     %s    %.0f %%"),G.IsRibbon() ? TEXT("云带") : TEXT("云团"),Id,
            G.bEnabled ? TEXT("可见") : TEXT("已隐藏"),G.Scale*100);
        Rows->AddSlot().AutoHeight().Padding(0,1)
            [Action(FName(*FString::Printf(TEXT("Group%d"),Id)),Name,
                [this,Id]{Model->Select(Id);Model->Message=TEXT("已选取元素");},
                [this,Id]{return Model->Selection==Id;})];
    }
}

void SCloudStudio::Tick(const FGeometry& G,double Time,float Delta)
{
    SCompoundWidget::Tick(G,Time,Delta);
    Model->Tick();
    auto* Texture=Model->Ready() ? Model->Layer->GetCanvas() : nullptr;
    if (Texture && (Mask.GetResourceObject()!=Texture || Revision!=Model->Layer->PreviewRevision()))
    {
        Revision=Model->Layer->PreviewRevision();
        Pad->Camera().Refresh();
    }
    if (Mask.GetResourceObject()!=Texture) Mask.SetResourceObject(Texture);
    FString Key=TEXT("Layer");
    if (Model->Ready())
        for (const auto& Group:Model->Current().Groups)
            Key+=FString::Printf(TEXT(" %d.%d.%.0f"),Group.Id,int(Group.bEnabled),Group.Scale*100);
    if (Key!=LastList) { LastList=Key; RebuildRows(); }
}

FReply SCloudStudio::OnPreviewKeyDown(const FGeometry&,const FKeyEvent& E)
{
    if (E.GetKey()==EKeys::F || (Model->bClean && E.GetKey()==EKeys::Escape))
    {
        CleanView();
        return FReply::Handled().ReleaseMouseCapture();
    }
    if (Model->bClean) return FReply::Unhandled();
    if (E.GetKey()==EKeys::Escape)
    {
        Model->Cancel();
        return FReply::Handled().ReleaseMouseCapture();
    }
    if (Model->bDragging) return FReply::Handled();
    if (E.IsControlDown() && E.GetKey()==EKeys::S && Model->Ready())
    {
        Model->Message=FEditorFileUtils::SaveLevel(Model->Layer->GetLevel()) ?
            TEXT("已保存当前关卡") : TEXT("未保存，请检查关卡与文件权限");
    }
    else if (E.GetKey()==EKeys::BackSpace && Model->Tool==ECloudTool::Ribbon) Model->RemoveKnot();
    else if (E.GetKey()==EKeys::Delete) Model->Delete();
    else if (E.IsControlDown() && E.GetKey()==EKeys::Z) Model->History(E.IsShiftDown());
    else if (E.IsControlDown() && E.GetKey()==EKeys::Y) Model->History(true);
    else return FReply::Unhandled();
    return FReply::Handled();
}

void SCloudStudio::Close()
{
    Model->Detach();
    Mask.SetResourceObject(nullptr);
}

namespace CloudStudio
{
namespace
{
TWeakPtr<SWindow> Window;
TWeakPtr<SCloudStudio> Editor;
FDelegateHandle MapHandle,PlayHandle,MenuHandle;
void CloseWindow()
{
    if (auto PanelWidget=Editor.Pin()) PanelWidget->Close();
    if (auto Win=Window.Pin()) Win->RequestDestroyWindow();
    Editor.Reset();
    Window.Reset();
}
void Menus()
{
    FToolMenuOwnerScoped Owner(TEXT("CloudStudio"));
    UToolMenu* Menu=UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
    Menu->FindOrAddSection("CloudTools",FText::FromString(TEXT("Stylized Cloud"))).AddMenuEntry(
        "CloudPainter",FText::FromString(TEXT("积云画布   Cloud Painter")),
        FText::FromString(TEXT("绘制云团、编辑样条云带和闭合云环")),FSlateIcon(),
        FUIAction(FExecuteAction::CreateLambda([]{Open();})));
}
}

TSharedPtr<SCloudStudio> Open(bool bTest)
{
    if (auto Win=Window.Pin())
    {
        Win->BringToFront();
        return Editor.Pin();
    }
    if (!GEditor || GEditor->PlayWorld) return {};
    TSharedPtr<SCloudStudio> Widget;
    auto Win=SNew(SWindow).Title(FText::FromString(TEXT("Stylized Cloud   /   积云画布")))
        .ClientSize(bTest ? FVector2D(1920,1080) : FVector2D(1380,820))
        .AutoCenter(bTest ? EAutoCenter::None : EAutoCenter::PreferredWorkArea)
        .SaneWindowPlacement(!bTest).CreateTitleBar(!bTest).ScreenPosition(FVector2D(0,0))
        .AdjustInitialSizeAndPositionForDPIScale(!bTest).MinWidth(1190).MinHeight(610)
        .SupportsMaximize(true).SupportsMinimize(true)
        [SAssignNew(Widget,SCloudStudio)];
    Window=Win;
    Editor=Widget;
    Win->SetOnWindowClosed(FOnWindowClosed::CreateLambda([](const TSharedRef<SWindow>& W)
    {
        if (Window.Pin()==W)
        {
            if (auto PanelWidget=Editor.Pin()) PanelWidget->Close();
            Editor.Reset();
            Window.Reset();
        }
    }));
    FSlateApplication::Get().AddWindow(Win);
    return Widget;
}

void StartDriver();
void StopDriver();

void Install()
{
    StartDriver();
    MenuHandle=UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&Menus));
    MapHandle=FEditorDelegates::OnMapOpened.AddLambda([](const FString&,bool){CloseWindow();});
    PlayHandle=FEditorDelegates::PreBeginPIE.AddLambda([](bool){CloseWindow();});
}

void Remove()
{
    StopDriver();
    FEditorDelegates::OnMapOpened.Remove(MapHandle);
    FEditorDelegates::PreBeginPIE.Remove(PlayHandle);
    UToolMenus::UnRegisterStartupCallback(MenuHandle);
    UToolMenus::UnregisterOwner(TEXT("CloudStudio"));
    CloseWindow();
}
}
