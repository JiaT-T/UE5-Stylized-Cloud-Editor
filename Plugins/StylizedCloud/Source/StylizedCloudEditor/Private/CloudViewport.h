#pragma once

#include "CloudSession.h"
#include "SEditorViewport.h"
#include "EditorViewportClient.h"

class FCloudViewClient final : public FEditorViewportClient
{
public:
    FCloudViewClient(TSharedRef<SEditorViewport> Widget,TSharedRef<FCloudSession> InSession);
    virtual void SetupViewForRendering(FSceneViewFamily& Family,FSceneView& View) override;
    virtual void Draw(FViewport* InViewport,FCanvas* Canvas) override;
    using FEditorViewportClient::Draw;
    virtual UWorld* GetWorld() const override;

    void Position(int32 Preset=0);
    void Orbit(FVector2D Delta);
    void Zoom(float Wheel);
    void Refresh();
    bool Project(FVector2f M,FVector2D Size,FVector2D& Pixel) const;
    bool Hit(FVector2D Pixel,FVector2D Size,FVector2f& M) const;
    static bool Intersect(FVector O,FVector D,double Z,FVector& Hit);

private:
    TSharedRef<FCloudSession> Session;
    FMatrix VP=FMatrix::Identity;
    FIntRect Rect{0,0,0,0};
    double Distance=900000, Pitch=-55, Yaw=0;
};

class SCloudView final : public SEditorViewport
{
public:
    SLATE_BEGIN_ARGS(SCloudView) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&,TSharedRef<FCloudSession> InSession);
    virtual TSharedRef<FEditorViewportClient> MakeEditorViewportClient() override;
    FCloudViewClient& Camera() const { return static_cast<FCloudViewClient&>(*GetViewportClient()); }
private:
    TSharedPtr<FCloudSession> Session;
};

class SCloudPad final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SCloudPad) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&,TSharedRef<FCloudSession> InSession);
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent&) override;
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override;
    virtual FReply OnMouseMove(const FGeometry&,const FPointerEvent&) override;
    virtual FReply OnMouseWheel(const FGeometry&,const FPointerEvent&) override;
    virtual void OnMouseCaptureLost(const FCaptureLostEvent&) override;
    virtual void OnMouseLeave(const FPointerEvent&) override;
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&,
        FSlateWindowElementList&,int32,const FWidgetStyle&,bool) const override;
    void Preset(int32 Index);
    bool Screen(FVector2f M,FVector2D& Absolute) const;
    FCloudViewClient& Camera() const { return View->Camera(); }

private:
    bool UpdatePoint(const FGeometry&,const FPointerEvent&);
    TSharedPtr<SCloudView> View;
    TSharedPtr<FCloudSession> Session;
    bool bOrbit=false,bInside=false;
    FVector2f CursorM{};
};
