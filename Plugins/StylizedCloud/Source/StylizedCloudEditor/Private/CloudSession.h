#pragma once
#include "PaintedCloudLayer.h"

enum class ECloudTool : uint8 { Draw, Erase, Move, Scale };

class FCloudSession
{
public:
    TWeakObjectPtr<APaintedCloudLayer> Layer;
    ECloudTool Tool = ECloudTool::Draw;
    int32 Selection = 0;
    float Radius = 1190, Strength = .92f, Hardness = .50f;
    bool bGrid = true, bShow = true, bDragging = false;
    FString Message;
    TFunction<void(double,double)> OnPreview;
    TFunction<void()> OnDrawn;

    bool Ready() const;
    void Attach(APaintedCloudLayer* Actor);
    void Detach();
    void StartGroup();
    bool Begin(FVector2f Point);
    void Drag(FVector2f Point);
    void Lift() { bLifted=true; }
    void Tick();
    void End();
    void Cancel();
    void Toggle();
    void Delete();
    void ShowPreview();
    bool CanHistory(bool bRedo) const;
    void History(bool bRedo);
    const FCloudDrawing& Current() const { return bDragging ? Draft : Layer->Drawing; }
    bool Inside(FVector2f Point) const;

private:
    void Save(FCloudDrawing&& Data, const TCHAR* Name);
    void Request(double Input);
    void Flush();
    FCloudDrawing Draft;
    int32 PreviousSelection = 0;
    bool bLifted = false;
    FVector2f Anchor{}, StartCentre{};
    float StartScale = 1;
    double Pending = 0, Last = 0;
};
