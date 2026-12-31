#include "CloudViewport.h"
#include "Editor.h"
#include "SceneView.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"

FCloudViewClient::FCloudViewClient(TSharedRef<SEditorViewport> Widget,TSharedRef<FCloudSession> InSession)
    : FEditorViewportClient(nullptr,nullptr,Widget),Session(InSession)
{
    SetViewMode(VMI_Lit);
    SetGameView(true);
    EngineShowFlags.SetGrid(false);
    EngineShowFlags.SetSelectionOutline(false);
    SetRealtime(true);
    Position(1);
}

UWorld* FCloudViewClient::GetWorld() const
{
    return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
}

void FCloudViewClient::SetupViewForRendering(FSceneViewFamily& Family,FSceneView& View)
{
    FEditorViewportClient::SetupViewForRendering(Family,View);
    VP=View.ViewMatrices.GetWorldToView()*View.ViewMatrices.ComputeProjectionNoAAMatrix();
    Rect=View.UnscaledViewRect;
}

void FCloudViewClient::Draw(FViewport* InViewport,FCanvas* Canvas)
{
    FEditorViewportClient::Draw(InViewport,Canvas);
    if (Session->OnDrawn) Session->OnDrawn();
}

void FCloudViewClient::Position(int32 Preset)
{
    if (!Session->Ready()) return;
    const auto* L=Session->Layer.Get();
    const double W=L->WidthM()*100.;
    const FVector P(L->GetActorLocation().X,L->GetActorLocation().Y,L->PlaneCm());
    if (Preset)
    {
        Yaw=0;
        ViewFOV=FOVAngle=62.f;
        if (Preset==1) { Pitch=-48; Distance=W*1.34; }
        if (Preset==2) { Pitch=-89.99; Distance=W*1.51; }
        if (Preset==3) { Pitch=10; Distance=W*.94; }
        if (Preset==4)
        {
            const double Rise=P.Z-3000.;
            Distance=FMath::Sqrt(Rise*Rise+FMath::Square(W*1.03));
            Pitch=FMath::RadiansToDegrees(FMath::Atan2(Rise,W*1.03));
        }
        if (Preset==5) { Pitch=-13; Yaw=152; Distance=W*1.07; }
        if (Preset==6) { Pitch=-65; Yaw=-23; Distance=W*1.26; }
    }
    const FRotator R(Pitch,Yaw,0);
    SetViewRotation(R);
    SetViewLocation(P-R.Vector()*Distance);
    Refresh();
}

void FCloudViewClient::Refresh()
{
    // An editor realtime override can stop drawing even while Slate is
    // updating. Invalidate just this view and resolve its temporal history.
    RequestRealTimeFrames(18);
    Invalidate(false,false);
}

void FCloudViewClient::Orbit(FVector2D Delta)
{
    Pitch=FMath::Clamp(Pitch-Delta.Y*.22,-89.99,22.);
    Yaw=FMath::UnwindDegrees(Yaw+Delta.X*.23);
    Position();
}

void FCloudViewClient::Zoom(float Wheel)
{
    Distance=FMath::Clamp(Distance*FMath::Pow(.89,double(Wheel)),120000.,2200000.);
    Position();
}

// The parallel-ray regression supplies a literal zero. Keep the checked
// division out of the caller's constant folding in MSVC unity builds.
FORCENOINLINE bool FCloudViewClient::Intersect(FVector O,FVector D,double Z,FVector& Hit)
{
    if (FMath::Abs(D.Z)<.003) return false;
    const double T=(Z-O.Z)/D.Z;
    if (T<=0 || T>5.e6) return false;
    Hit=O+D*T;
    return !Hit.ContainsNaN();
}

bool FCloudViewClient::Hit(FVector2D Pixel,FVector2D Size,FVector2f& M) const
{
    if (!Session->Ready() || Rect.IsEmpty() || Size.X<=0 || Size.Y<=0 ||
        Pixel.X<0 || Pixel.Y<0 || Pixel.X>=Size.X || Pixel.Y>=Size.Y) return false;
    // Retain fractional Slate pixels. Rounding down can displace a stamp by metres.
    const FVector2D Ndc=(Pixel/Size-FVector2D(.5,.5))*FVector2D(2.,-2.);
    const auto Inv=VP.Inverse();
    auto Unproject=[&](double Z)
    {
        const auto H=Inv.TransformFVector4(FVector4(Ndc.X,Ndc.Y,Z,1.));
        return FVector(H.X,H.Y,H.Z)/H.W;
    };
    const FVector Origin=Unproject(1.);
    const FVector Direction=(Unproject(.01)-Origin).GetSafeNormal();
    FVector World;
    if (!Intersect(Origin,Direction,Session->Layer->PlaneCm(),World)) return false;
    const FVector Delta=(World-Session->Layer->GetActorLocation())*.01;
    M=FVector2f(Delta.X,Delta.Y);
    return Session->Inside(M);
}

bool FCloudViewClient::Project(FVector2f M,FVector2D Size,FVector2D& Pixel) const
{
    if (!Session->Ready() || Rect.IsEmpty()) return false;
    const auto Centre=Session->Layer->GetActorLocation();
    const FVector World(Centre.X+M.X*100.,Centre.Y+M.Y*100.,Session->Layer->PlaneCm());
    if (!FSceneView::ProjectWorldToScreen(World,Rect,VP,Pixel)) return false;
    Pixel=(Pixel-FVector2D(Rect.Min))/FVector2D(Rect.Size())*Size;
    return true;
}

void SCloudView::Construct(const FArguments&,TSharedRef<FCloudSession> InSession)
{
    Session=InSession;
    SEditorViewport::Construct(SEditorViewport::FArguments());
}

TSharedRef<FEditorViewportClient> SCloudView::MakeEditorViewportClient()
{
    return MakeShared<FCloudViewClient>(SharedThis(this),Session.ToSharedRef());
}

void SCloudPad::Construct(const FArguments&,TSharedRef<FCloudSession> InSession)
{
    Session=InSession;
    SetClipping(EWidgetClipping::ClipToBounds);
    ChildSlot[SAssignNew(View,SCloudView,InSession).Visibility(EVisibility::HitTestInvisible)];
}

bool SCloudPad::UpdatePoint(const FGeometry& G,const FPointerEvent& E)
{
    const FVector2D P=G.AbsoluteToLocal(E.GetScreenSpacePosition());
    const bool bWasInside=bInside;
    bInside=Camera().Hit(P,G.GetLocalSize(),CursorM);
    if (bInside && !bWasInside && Session->Message.StartsWith(TEXT("未命中"))) Session->Message=TEXT("左键编辑，右键环绕，滚轮远近");
    if (!bInside && Session->Ready())
        Session->Message=TEXT("未命中工作平面或已越界，切回俯视或移入网格");
    return bInside;
}

void SCloudPad::Preset(int32 Index)
{
    Session->Cancel();
    bInside=false;
    Session->bGrid=Index==1 || Index==2;
    Camera().Position(Index);
}

bool SCloudPad::Screen(FVector2f M,FVector2D& Absolute) const
{
    const auto& G=GetCachedGeometry();
    FVector2D Local;
    if (!Camera().Project(M,G.GetLocalSize(),Local)) return false;
    Absolute=G.LocalToAbsolute(Local);
    return true;
}

FReply SCloudPad::OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E)
{
    if (!Session->Ready() || bOrbit || Session->bDragging) return FReply::Handled();
    if (E.GetEffectingButton()==EKeys::RightMouseButton) { bOrbit=true; bInside=false; }
    else
    {
        if (Session->bClean || E.GetEffectingButton()!=EKeys::LeftMouseButton || !UpdatePoint(G,E)) return FReply::Handled();
        int32 Handle=INDEX_NONE;
        const auto* Group=Session->Selected();
        if (Session->Tool==ECloudTool::Ribbon && !Session->bGrid) return FReply::Handled();
        if (Session->Tool==ECloudTool::Ribbon && Group)
        {
            double Best=14.;
            for (int I=0;I<Group->Ribbon.Points.Num();++I)
            {
                FVector2D Pixel;
                if (!Camera().Project(Group->World(Group->Ribbon.Points[I].Position),G.GetLocalSize(),Pixel)) continue;
                const double D=(G.AbsoluteToLocal(E.GetScreenSpacePosition())-Pixel).Size();
                if (D<Best) { Handle=I; Best=D; }
            }
        }
        if (!Session->Begin(CursorM,Handle,E.IsShiftDown())) return FReply::Handled();
    }
    return FReply::Handled().PreventThrottling().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this));
}

FReply SCloudPad::OnMouseButtonUp(const FGeometry& G,const FPointerEvent& E)
{
    if (E.GetEffectingButton()==EKeys::RightMouseButton && bOrbit) bOrbit=false;
    else if (E.GetEffectingButton()==EKeys::LeftMouseButton && Session->bDragging)
    {
        if (UpdatePoint(G,E)) Session->Drag(CursorM);
        Session->End();
    }
    else return FReply::Handled();
    return FReply::Handled().ReleaseMouseCapture();
}

FReply SCloudPad::OnMouseMove(const FGeometry& G,const FPointerEvent& E)
{
    if (bOrbit) Camera().Orbit(E.GetCursorDelta());
    else if (UpdatePoint(G,E))
    {
        if (Session->bDragging) Session->Drag(CursorM);
    }
    else Session->Lift();
    return FReply::Handled();
}

void SCloudPad::OnMouseCaptureLost(const FCaptureLostEvent&)
{
    bOrbit=false;
    Session->Cancel();
}

void SCloudPad::OnMouseLeave(const FPointerEvent& E)
{
    bInside=false;
    SCompoundWidget::OnMouseLeave(E);
}

FReply SCloudPad::OnMouseWheel(const FGeometry&,const FPointerEvent& E)
{
    if (!Session->bDragging) Camera().Zoom(E.GetWheelDelta());
    return FReply::Handled();
}

int32 SCloudPad::OnPaint(const FPaintArgs& Args,const FGeometry& G,const FSlateRect& Clip,
    FSlateWindowElementList& Out,int32 Base,const FWidgetStyle& Style,bool bEnabled) const
{
    int32 L=SCompoundWidget::OnPaint(Args,G,Clip,Out,Base,Style,bEnabled)+1;
    if (!Session->Ready() || Session->bClean) return L;
    const FVector2D Size=G.GetLocalSize();
    auto Line=[&](FVector2f A,FVector2f B,FLinearColor Color,float Thickness)
    {
        FVector2D PA,PB;
        if (Camera().Project(A,Size,PA) && Camera().Project(B,Size,PB))
        {
            TArray<FVector2f> Points{FVector2f(PA),FVector2f(PB)};
            FSlateDrawElement::MakeLines(Out,L,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,Color,true,Thickness);
        }
    };
    if (Session->bGrid)
    {
        const float R=.5f*Session->Layer->WidthM();
        for (int32 I=-4;I<=4;++I)
        {
            const float T=I*R*.25f;
            const FLinearColor Ink(.20f,.85f,1.f,FMath::Abs(I)==4?.95f:(I?.19f:.48f));
            Line({T,-R},{T,R},Ink,1.f);
            Line({-R,T},{R,T},Ink,1.f);
        }
        for (auto& Group:Session->Current().Groups)
        {
            if (Group.Id!=Session->Selection || !Group.bEnabled) continue;
            if (Group.IsRibbon())
            {
                TArray<FCloudKnot> Curve;
                CloudMask::Sample(Group,Session->Layer->WidthM(),Curve);
                for (int I=1;I<Curve.Num();I++)
                {
                    Line(Curve[I-1].Position,Curve[I].Position,FLinearColor(.008f,.025f,.04f),5.f);
                    Line(Curve[I-1].Position,Curve[I].Position,FLinearColor(.19f,.96f,.86f),2.f);
                }
                for (int I=0;I<Group.Ribbon.Points.Num();++I)
                {
                    FVector2D P;
                    if (!Camera().Project(Group.World(Group.Ribbon.Points[I].Position),Size,P)) continue;
                    const bool Active=I==Session->Knot;
                    static const FSlateRoundedBoxBrush Dot(FLinearColor::White,16.f);
                    auto Circle=[&](float Radius,FLinearColor Color,int32 Depth)
                    {
                        const FVector2f D(Radius,Radius);
                        FSlateDrawElement::MakeBox(Out,Depth,
                            G.ToPaintGeometry(D*2.f,FSlateLayoutTransform(FVector2f(P)-D)),
                            &Dot,ESlateDrawEffect::None,Color);
                    };
                    Circle(Active?12.f:9.f,FLinearColor(.005f,.023f,.043f),L+1);
                    Circle(Active?9.f:6.f,Active ? FLinearColor(1.f,.54f,.03f) :
                        FLinearColor(.52f,1.f,.94f),L+2);
                }
                L+=2;
                continue;
            }
            const FLinearColor Gold(1,.58f,.07f);
            Line(Group.Centre-FVector2f(85,0),Group.Centre+FVector2f(85,0),Gold,2.f);
            Line(Group.Centre-FVector2f(0,85),Group.Centre+FVector2f(0,85),Gold,2.f);
        }
    }
    if (bInside && !bOrbit && (Session->bGrid || Session->bDragging))
    {
        const auto Tool=Session->Tool;
        const float R=Tool==ECloudTool::Ribbon ? 60.f : (Tool==ECloudTool::Move || Tool==ECloudTool::Scale) ? 100.f : Session->Radius;
        const FLinearColor Ink=Tool==ECloudTool::Erase ? FLinearColor(1,.18f,.08f) : FLinearColor(.015f,1,.73f);
        auto At=[&](int32 I){return CursorM+R*FVector2f(FMath::Cos(I*PI/32.f),FMath::Sin(I*PI/32.f));};
        for (int32 I=0;I<64;++I) Line(At(I),At(I+1),Ink,2.f);
        Line(CursorM-FVector2f(45,0),CursorM+FVector2f(45,0),Ink,2.f);
        Line(CursorM-FVector2f(0,45),CursorM+FVector2f(0,45),Ink,2.f);
    }
    return L;
}
