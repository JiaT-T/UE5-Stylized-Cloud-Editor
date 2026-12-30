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
    Pending=0;
    Draft={};
}

void FCloudSession::StartGroup()
{
    Cancel();
    Selection=0;
    Tool=ECloudTool::Draw;
    Message=TEXT("在网格内按下左键，画出新云团");
}

bool FCloudSession::Inside(FVector2f P) const
{
    return Ready() && !P.ContainsNaN() && P.GetAbsMax()<Layer->WidthM()*.5f;
}

bool FCloudSession::Begin(FVector2f Point)
{
    const double Input=FPlatformTime::Seconds();
    if (!Inside(Point) || bDragging || GEditor->IsTransactionActive()) return false;
    PreviousSelection=Selection;
    Draft=Layer->Drawing;
    Anchor=Point;
    bLifted=false;
    if (Tool==ECloudTool::Move || Tool==ECloudTool::Scale)
    {
        const int32 Hit=CloudMask::Pick(Draft,Layer->WidthM(),Point,Selection);
        if (Hit) Selection=Hit;
        else if (Tool==ECloudTool::Move)
        {
            Message=TEXT("请在云团的平面投影内按下左键");
            return false;
        }
    }
    FCloudGroup* Group=Draft.Find(Selection);
    if (Tool==ECloudTool::Draw && !Group)
    {
        Group=&Draft.Add(Point);
        Selection=Group->Id;
    }
    if (!Group || !Group->bEnabled)
    {
        Message=TEXT("请先选择一个已启用的云团");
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
    if (Tool==ECloudTool::Move)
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
    if (!bDragging && Selection && !Layer->Drawing.Find(Selection)) Selection=0;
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
    const TCHAR* Label=Tool==ECloudTool::Move ? TEXT("移动云团") :
        Tool==ECloudTool::Scale ? TEXT("缩放云团") :
        Tool==ECloudTool::Erase ? TEXT("擦除笔划") : TEXT("绘制笔划");
    Save(MoveTemp(Draft),Label);
    Pending=0;
}

void FCloudSession::Cancel()
{
    if (!bDragging) return;
    bDragging=false;
    Selection=PreviousSelection;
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
        Save(MoveTemp(Next),TEXT("切换云团可见性"));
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
        Save(MoveTemp(Next),TEXT("删除云团"));
    }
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
    const int32 Before=Layer->Drawing.Groups.Num();
    if (bRedo) GEditor->RedoTransaction();
    else GEditor->UndoTransaction();
    if (!Ready()) return;
    if (Layer->Drawing.Groups.Num()>Before && !Selection) Selection=Layer->Drawing.Groups.Last().Id;
    if (!bShow) Layer->Present(Layer->Drawing,false);
    Tick();
    Message=bRedo ? TEXT("已重做") : TEXT("已撤销");
}
