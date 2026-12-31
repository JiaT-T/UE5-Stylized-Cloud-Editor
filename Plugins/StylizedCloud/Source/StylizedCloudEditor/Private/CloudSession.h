#pragma once
#include "PaintedCloudLayer.h"

enum class ECloudTool : uint8 { Draw, Erase, Move, Scale, Ribbon };

enum class EBandField : uint8 { Width, Strength, Edge, Seed };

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
    void StartRibbon();
    void CloseLoop();
    void RemoveKnot();
    void Reorder(int Step);
    float BandValue(EBandField Field) const;
    void BeginParameter();
    void SetParameter(EBandField Field,float Value);
    bool bParameter=false, bClean=false;
    void Select(int32 Id);
    const FCloudGroup* Selected() const;
    int32 Knot=INDEX_NONE;
    bool Begin(FVector2f Point,int32 Handle=INDEX_NONE,bool Insert=false);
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
    int32 PreviousSelection = 0, PreviousKnot=INDEX_NONE;
    FVector2f StartPoint=FVector2f::ZeroVector;
    bool bAdded=false;
    bool bLifted = false;
    FVector2f Anchor{}, StartCentre{};
    float StartScale = 1;
    double Pending = 0, Last = 0;
};
