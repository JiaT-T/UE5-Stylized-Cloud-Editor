#include "CloudSession.h"
#include "Editor.h"
#include "Editor/Transactor.h"
#include "ScopedTransaction.h"

namespace { constexpr auto CloudTransactionKey = TEXT("StylizedCloud.G2"); }

bool FCloudSession::Ready() const
{
    return GEditor && !GEditor->PlayWorld && Layer.IsValid()
        && Layer->GetWorld()==GEditor->GetEditorWorldContext().World();
}

void FCloudSession::Attach(APaintedCloudLayer* Actor)
{
    Detach();
    Layer = Actor;
    Selection = 0;
    if (Ready())
    {
        Actor->SetFlags(RF_Transactional);
        Actor->Apply();
        StartGroup();
    }
}

void FCloudSession::Detach()
{
    if (Ready() && (bDragging || !bShow)) Layer->Apply();
    Layer.Reset();
    bDragging=false;
    bShow=true;
    bParameter=false;
    Pending=0;
    Draft={};
}

void FCloudSession::StartGroup()
{
    Cancel();
    Selection=0;
    Knot=INDEX_NONE;
    Tool=ECloudTool::Draw;
    Message=TEXT("在网格内按下左键，画出新云团");
}

const FCloudGroup* FCloudSession::Selected() const
{
    return Ready() ? Current().Groups.FindByPredicate([this](const auto& G){return G.Id==Selection;}) : nullptr;
}

void FCloudSession::Select(int32 Id)
{
    Selection=Id;
    Knot=INDEX_NONE;
    if (const auto* G=Selected())
    {
        if (G->IsRibbon()) { Tool=ECloudTool::Ribbon; Knot=0; bGrid=true; }
        else if (Tool==ECloudTool::Ribbon) Tool=ECloudTool::Draw;
    }
}

void FCloudSession::StartRibbon()
{
    Cancel();
    Select(0);
    Tool=ECloudTool::Ribbon;
    bGrid=true;
    Message=TEXT("左键依次放置控制点，拖动圆点调整曲线");
}

bool FCloudSession::Inside(FVector2f P) const
{
    return Ready() && !P.ContainsNaN() && P.GetAbsMax()<Layer->WidthM()*.5f;
}

bool FCloudSession::Begin(FVector2f Point,int32 Handle,bool Insert)
{
    const double Input=FPlatformTime::Seconds();
    if (!Inside(Point) || bDragging || GEditor->IsTransactionActive()) return false;
    PreviousSelection=Selection;
    PreviousKnot=Knot;
    bAdded=false;
    Draft=Layer->Drawing;
    Anchor=Point;
    bLifted=false;
    if (Tool==ECloudTool::Move || Tool==ECloudTool::Scale)
    {
        const int32 Hit=CloudMask::Pick(Draft,Layer->WidthM(),Point,Selection);
        if (Hit) Selection=Hit;
        else if (Tool==ECloudTool::Move)
        {
            Message=TEXT("请在元素的平面投影内按下左键");
            return false;
        }
    }
    FCloudGroup* Group=Draft.Find(Selection);
    if (Tool==ECloudTool::Ribbon)
    {
        if (!Group || !Group->IsRibbon())
        {
            Group=&Draft.Add(FVector2f::ZeroVector);
            Selection=Group->Id;
            Group->Ribbon.Seed=Group->Id*17;
        }
        if (!Group->bEnabled) { Message=TEXT("请先启用云带"); return false; }
        auto& Points=Group->Ribbon.Points;
        if (Points.IsValidIndex(Handle)) Knot=Handle;
        else
        {
            if (Group->Ribbon.bClosed && !Insert)
            {
                Message=TEXT("已闭合，拖动圆点或按 Shift 在所选点后插入");
                return false;
            }
            const int32 Index=Insert && Points.IsValidIndex(Knot) ? Knot+1 : Points.Num();
            FCloudKnot NewPoint;
            NewPoint.Position=Group->Local(Point);
            NewPoint.Radius/=Group->Scale;
            Points.Insert(NewPoint,Index);
            Knot=Index;
            bAdded=true;
        }
        StartPoint=Points[Knot].Position;
        bDragging=true;
        if (bAdded) Request(Input);
        return true;
    }
    if (Group && Group->IsRibbon() && (Tool==ECloudTool::Draw || Tool==ECloudTool::Erase))
    {
        Message=TEXT("画笔只作用于手绘云团，请选择或新建云团");
        return false;
    }
    if (Tool==ECloudTool::Draw && !Group)
    {
        Group=&Draft.Add(Point);
        Selection=Group->Id;
    }
    if (!Group || !Group->bEnabled)
    {
        Message=TEXT("请先选择一个已启用的元素");
        return false;
    }
    StartCentre=Group->Centre;
    StartScale=Group->Scale;
    bDragging=true;
    if (Tool==ECloudTool::Draw || Tool==ECloudTool::Erase)
    {
        auto& Stroke=Group->Strokes.AddDefaulted_GetRef();
        Stroke.Radius=Radius/Group->Scale;
        Stroke.Strength=Strength;
        Stroke.Hardness=Hardness;
        Stroke.Seed=Group->Id*191 + Group->Strokes.Num()*271;
        Stroke.bErase=Tool==ECloudTool::Erase;
        Stroke.Knots.Add(Group->Local(Point));
        Request(Input);
    }
    Message=TEXT("松开提交  ·  Esc 取消");
    return true;
}

void FCloudSession::Drag(FVector2f Point)
{
    const double Input=FPlatformTime::Seconds();
    if (!bDragging || !Inside(Point)) { Lift(); return; }
    auto* Group=Draft.Find(Selection);
    if (!Group) return;
    if (Tool==ECloudTool::Ribbon)
    {
        if (!Group->Ribbon.Points.IsValidIndex(Knot)) return;
        auto& P=Group->Ribbon.Points[Knot].Position;
        const auto Local=StartPoint+(Point-Anchor)/Group->Scale;
        if (P.Equals(Local,.01f)) return;
        P=Local;
    }
    else if (Tool==ECloudTool::Move)
    {
        const float Limit=Layer->WidthM()*.49f;
        const auto C=StartCentre+(Point-Anchor);
        Group->Centre=Point.Equals(Anchor,.01f) ? StartCentre :
            FVector2f(FMath::Clamp(C.X,-Limit,Limit),FMath::Clamp(C.Y,-Limit,Limit));
    }
    else if (Tool==ECloudTool::Scale)
    {
        Group->Scale=FMath::Clamp(StartScale*FMath::Exp2((Point.Y-Anchor.Y)/1400.f),.25f,3.f);
    }
    else
    {
        auto& S=Group->Strokes.Last();
        const auto P=Group->Local(Point);
        if (P.Equals(S.Knots.Last(),.01f)) return;
        if (bLifted) S.Breaks.Add(S.Knots.Num());
        S.Knots.Add(P);
    }
    bLifted=false;
    Request(Input);
}

void FCloudSession::Request(double Input)
{
    if (!Pending) Pending=Input;
    Tick();
}

void FCloudSession::Tick()
{
    if (!Ready()) return;
    if (bDragging && Pending && FPlatformTime::Seconds()-Last>=1./40.) Flush();
    if (!bDragging && Selection && !Layer->Drawing.Find(Selection)) Select(0);
    if (const auto* G=Selected(); G && G->IsRibbon())
        Knot=FMath::Clamp(Knot,0,G->Ribbon.Points.Num()-1);
}

void FCloudSession::Flush()
{
    const double Start=FPlatformTime::Seconds();
    const double Input=Pending ? Pending : Start;
    Layer->Present(Current(),bShow);
    Last=FPlatformTime::Seconds();
    if (OnPreview) OnPreview(Input,(Last-Start)*1000.);
    Pending=0;
}

void FCloudSession::Save(FCloudDrawing&& Data, const TCHAR* Name)
{
    if (!Ready()) return;
    if (GEditor->IsTransactionActive() || FCloudDrawing::StaticStruct()->CompareScriptStruct(&Data,&Layer->Drawing,PPF_None))
    {
        Layer->Present(Layer->Drawing,bShow);
        return;
    }
    {
        const FScopedTransaction Transaction(CloudTransactionKey,FText::FromString(Name),Layer.Get());
        Layer->Modify();
        Layer->Drawing=MoveTemp(Data);
    }
    Flush();
    Message=Name;
    GEditor->RedrawLevelEditingViewports();
}

void FCloudSession::End()
{
    if (!bDragging) return;
    if (!Pending) Pending=FPlatformTime::Seconds();
    bDragging=false;
    const TCHAR* Label=bParameter ? TEXT("调整云带参数") : Tool==ECloudTool::Ribbon ? (bAdded ? TEXT("放置控制点") : TEXT("移动控制点")) :
        Tool==ECloudTool::Move ? TEXT("移动元素") :
        Tool==ECloudTool::Scale ? TEXT("缩放元素") :
        Tool==ECloudTool::Erase ? TEXT("擦除笔划") : TEXT("绘制笔划");
    bParameter=false;
    Save(MoveTemp(Draft),Label);
    Pending=0;
}

void FCloudSession::Cancel()
{
    if (!bDragging) return;
    bDragging=false;
    bParameter=false;
    Selection=PreviousSelection;
    Knot=PreviousKnot;
    Draft={};
    Pending=0;
    if (Ready()) Layer->Present(Layer->Drawing,bShow);
    Message=TEXT("已取消，原始云形已恢复");
}

void FCloudSession::Toggle()
{
    if (!Ready() || bDragging) return;
    auto Next=Layer->Drawing;
    if (auto* G=Next.Find(Selection))
    {
        G->bEnabled=!G->bEnabled;
        Save(MoveTemp(Next),TEXT("切换元素可见性"));
    }
}

void FCloudSession::Delete()
{
    if (!Ready() || bDragging) return;
    auto Next=Layer->Drawing;
    if (Next.Groups.RemoveAll([this](const auto& G){ return G.Id==Selection; }))
    {
        Selection=0;
        Tool=ECloudTool::Draw;
        Save(MoveTemp(Next),TEXT("删除元素"));
    }
}


void FCloudSession::CloseLoop()
{
    if (!Ready() || bDragging) return;
    auto Next=Layer->Drawing;
    auto* G=Next.Find(Selection);
    if (!G || G->Ribbon.Points.Num()<3) return;
    G->Ribbon.bClosed=!G->Ribbon.bClosed;
    Tool=ECloudTool::Ribbon;
    Save(MoveTemp(Next),TEXT("切换云带首尾连接"));
}

void FCloudSession::RemoveKnot()
{
    if (!Ready() || bDragging) return;
    auto Next=Layer->Drawing;
    auto* G=Next.Find(Selection);
    if (!G || !G->Ribbon.Points.IsValidIndex(Knot)) return;
    auto& Points=G->Ribbon.Points;
    if (Points.Num()==1) { Delete(); return; }
    Points.RemoveAt(Knot);
    if (Points.Num()<3) G->Ribbon.bClosed=false;
    Knot=FMath::Min(Knot,Points.Num()-1);
    Save(MoveTemp(Next),TEXT("删除控制点"));
}

void FCloudSession::Reorder(int Step)
{
    if (!Ready() || bDragging) return;
    auto Next=Layer->Drawing;
    const int I=Next.Groups.IndexOfByPredicate([this](const auto& G){return G.Id==Selection;});
    if (I==INDEX_NONE || !Next.Groups.IsValidIndex(I+Step)) return;
    Next.Groups.Swap(I,I+Step);
    Save(MoveTemp(Next),TEXT("调整元素顺序"));
}

float FCloudSession::BandValue(EBandField Field) const
{
    const auto* G=Selected();
    if (!G || !G->Ribbon.Points.IsValidIndex(Knot)) return 0;
    const FCloudKnot& P=G->Ribbon.Points[Knot];
    switch (Field)
    {
        case EBandField::Width: return P.Radius*2*G->Scale;
        case EBandField::Strength: return P.Strength;
        case EBandField::Edge: return G->Ribbon.Hardness;
        default: return float(G->Ribbon.Seed);
    }
}

void FCloudSession::BeginParameter()
{
    if (!Ready() || bDragging || GEditor->IsTransactionActive()) return;
    const auto* G=Selected();
    if (!G || !G->Ribbon.Points.IsValidIndex(Knot)) return;
    PreviousSelection=Selection;
    PreviousKnot=Knot;
    Draft=Layer->Drawing;
    bParameter=true;
    bDragging=true;
}

void FCloudSession::SetParameter(EBandField Field,float Value)
{
    if (!bParameter || !bDragging) return;
    const double Input=FPlatformTime::Seconds();
    auto* G=Draft.Find(Selection);
    if (!G || !G->Ribbon.Points.IsValidIndex(Knot)) return;
    auto& P=G->Ribbon.Points[Knot];
    switch (Field)
    {
        case EBandField::Width: P.Radius=Value*.5f/G->Scale; break;
        case EBandField::Strength: P.Strength=Value; break;
        case EBandField::Edge: G->Ribbon.Hardness=Value; break;
        case EBandField::Seed: G->Ribbon.Seed=FMath::RoundToInt(Value); break;
    }
    Request(Input);
}

void FCloudSession::ShowPreview()
{
    if (!Ready() || bDragging) return;
    bShow=!bShow;
    Layer->Present(Layer->Drawing,bShow);
    Message=bShow ? TEXT("已恢复体积预览") : TEXT("预览已关闭，遮罩仍可编辑");
}

bool FCloudSession::CanHistory(bool bRedo) const
{
    if (!Ready() || bDragging || !GEditor->Trans || GEditor->IsTransactionActive()) return false;
    const auto Entry=bRedo ? GEditor->Trans->GetRedoContext() : GEditor->Trans->GetUndoContext();
    return Entry.Context==CloudTransactionKey && Entry.PrimaryObject==Layer.Get();
}

void FCloudSession::History(bool bRedo)
{
    if (!CanHistory(bRedo)) return;
    TSet<int32> Before;
    for (const auto& Group:Layer->Drawing.Groups) Before.Add(Group.Id);
    if (bRedo) GEditor->RedoTransaction();
    else GEditor->UndoTransaction();
    if (!Ready()) return;
    // The restored item need not be last after reordering a mixed drawing.
    for (const auto& Group:Layer->Drawing.Groups)
        if (!Before.Contains(Group.Id)) { Select(Group.Id); break; }
    if (!bShow) Layer->Present(Layer->Drawing,false);
    Tick();
    Message=bRedo ? TEXT("已重做") : TEXT("已撤销");
}
