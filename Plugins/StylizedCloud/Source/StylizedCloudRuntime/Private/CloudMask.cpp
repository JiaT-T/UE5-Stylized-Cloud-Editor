#include "PaintedCloudLayer.h"
#include "Serialization/MemoryWriter.h"
#include "Misc/Crc.h"

FCloudGroup* FCloudDrawing::Find(int32 Id)
{
    return Groups.FindByPredicate([Id](const FCloudGroup& Group){ return Group.Id == Id; });
}

FCloudGroup& FCloudDrawing::Add(FVector2f Centre)
{
    FCloudGroup& G = Groups.AddDefaulted_GetRef();
    G.Id = NextId++;
    G.Centre = Centre;
    return G;
}

uint32 FCloudDrawing::Digest() const
{
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes);
    FCloudDrawing Copy(*this);
    StaticStruct()->SerializeBin(Writer, &Copy);
    return FCrc::MemCrc32(Bytes.GetData(),Bytes.Num());
}

namespace CloudMask
{
namespace
{
// Equal distance resampling carries the unused interval between events.
// Exact endpoints matter for a click or a short segment.
template<class T>
void Resample(const FCloudStroke& S, T Emit)
{
    const double Spacing = S.Radius * .29;
    double Until = Spacing;
    int32 Index = 0;
    bool bAtEnd = false;
    for (int32 K=0; K<S.Knots.Num(); ++K)
    {
        const FVector2f B = S.Knots[K];
        if (!K || S.Breaks.Contains(K))
        {
            if (K && !bAtEnd) Emit(S.Knots[K-1], Index++);
            Emit(B, Index++);
            Until = Spacing;
            bAtEnd = true;
            continue;
        }
        const FVector2f A = S.Knots[K-1];
        const double Length = (B-A).Size();
        if (Length < 1.e-5) continue;
        while (Until <= Length)
        {
            Emit(A+(B-A)*float(Until/Length), Index++);
            Until += Spacing;
        }
        Until -= Length;
        bAtEnd = Spacing-Until < .0001;
    }
    if (!bAtEnd && !S.Knots.IsEmpty()) Emit(S.Knots.Last(), Index);
}

void Cap(TArray<uint8>& Ink,FVector2f Centre,float Rx,float Ry,float Peak,
         const FCloudStroke& S,FIntRect& Affected)
{
    const int32 X0 = FMath::Max(0,FMath::FloorToInt(Centre.X - Rx));
    const int32 Y0 = FMath::Max(0,FMath::FloorToInt(Centre.Y - Ry));
    const int32 X1 = FMath::Min(Side,FMath::CeilToInt(Centre.X + Rx));
    const int32 Y1 = FMath::Min(Side,FMath::CeilToInt(Centre.Y + Ry));
    if (X0>=X1 || Y0>=Y1) return;
    Affected.Min.X = FMath::Min(Affected.Min.X,X0);
    Affected.Min.Y = FMath::Min(Affected.Min.Y,Y0);
    Affected.Max.X = FMath::Max(Affected.Max.X,X1);
    Affected.Max.Y = FMath::Max(Affected.Max.Y,Y1);
    const float InvX = 1.f/Rx, InvY = 1.f/Ry;
    const float Edge = .05f + .89f*S.Hardness;
    for (int32 Y=Y0; Y<Y1; ++Y)
    {
        const float Dy2 = FMath::Square((Y+.5f-Centre.Y)*InvY);
        for (int32 X=X0; X<X1; ++X)
        {
            const float D2 = Dy2 + FMath::Square((X+.5f-Centre.X)*InvX);
            if (D2>=1.f) continue;
            const float T = FMath::Clamp((1.f-D2)/(1.f-Edge),0.f,1.f);
            const float Falloff = T*T*(3.f-2.f*T);
            const float Dome = S.bErase ? 1.f : FMath::Sqrt(1.f-D2);
            auto& Dest = Ink[Y*Side+X];
            Dest = FMath::Max(Dest,uint8(Peak*Falloff*Dome+.5f));
        }
    }
}

// Keep the height envelope continuous but let smaller peaks fall to a low
// skirt. All ellipses fit inside the brush, including their feathered rim.
void Stamp(TArray<uint8>& Ink,FVector2f C,float R,const FCloudStroke& S,int32 Index,
           FRandomStream& Rand,FIntRect& Rect)
{
    const float Gain=255.f*S.Strength;
    if (S.bErase)
    {
        Cap(Ink,C,R,R,Gain,S,Rect);
        return;
    }
    const float Peak=Index ? Rand.FRandRange(.62f,1.f) : 1.f;
    const float X=R*Rand.FRandRange(.66f,.80f);
    const float Y=R*Rand.FRandRange(.65f,.81f);
    Cap(Ink,C,X,Y,Gain*Peak,S,Rect);
    Cap(Ink,C,R,R,Gain*.33f,S,Rect);
    const float Phase=Rand.FRandRange(0.f,2.f*PI);
    const int Count=Index ? 3 : 5;
    for (int I=0;I<Count;I++)
    {
        const float Angle=Phase+2.f*PI*I/Count;
        const FVector2f Axis(FMath::Cos(Angle),FMath::Sin(Angle));
        const float Offset=Rand.FRandRange(.49f,.69f);
        const float Size=R*(1.f-Offset);
        const float Growth=Rand.FRandRange(.33f,.69f);
        Cap(Ink,C+Axis*(Offset*R),Size,Size*.91f,Gain*Peak*Growth,S,Rect);
    }
}

void RenderGroup(const FCloudGroup& G, float PixelsPerM, TArray<uint8>& Image, TArray<uint8>& Ink)
{
    Image.Reset();
    Image.AddZeroed(Side*Side);
    for (const FCloudStroke& S : G.Strokes)
    {
        if (S.Radius<=0 || S.Strength<=0) continue;
        FRandomStream Random(S.Seed);
        FIntRect Rect(Side,Side,0,0);
        Resample(S,[&](FVector2f P,int32 Index)
        {
            const FVector2f C = (G.Centre + P*G.Scale)*PixelsPerM + FVector2f(Side*.5f);
            Stamp(Ink,C,S.Radius*G.Scale*PixelsPerM,S,Index,Random,Rect);
        });
        // Accumulate this stroke only once per pixel, including erasure.
        for (int32 Y=Rect.Min.Y; Y<Rect.Max.Y; ++Y)
        for (int32 X=Rect.Min.X; X<Rect.Max.X; ++X)
        {
            const int32 I = Y*Side + X;
            Image[I] = S.bErase ? uint8(FMath::Max(0,int32(Image[I])-Ink[I]))
                                : FMath::Max(Image[I],Ink[I]);
            Ink[I] = 0;
        }
    }
}
}

bool Raster(const FCloudDrawing& Source, float WidthM, TArray<uint8>& Out, FCloudUpdateTime* Time)
{
    const double Start=FPlatformTime::Seconds();
    if (Time) *Time={};
    Out.Reset();
    Out.AddZeroed(Side*Side);
    TArray<uint8> Image, Ink;
    Ink.AddZeroed(Side*Side);
    for (const auto& G : Source.Groups)
    {
        if (!G.bEnabled) continue;
        if (G.IsRibbon()) RenderRibbon(G,Side/WidthM,Image,Time);
        else
        {
            const double Begin=FPlatformTime::Seconds();
            RenderGroup(G,Side/WidthM,Image,Ink);
            if (Time) Time->RasterMs+=(FPlatformTime::Seconds()-Begin)*1000.;
        }
        for (int32 I=0; I<Side*Side; ++I) Out[I]=FMath::Max(Out[I],Image[I]);
    }
    // Soften the last few texels inside the finite square instead of a hard cut.
    constexpr int32 Rim = 12;
    bool bCovered = false;
    for (int32 Y=0; Y<Side; ++Y)
    for (int32 X=0; X<Side; ++X)
    {
        uint8& V = Out[Y*Side+X];
        if (!V) continue;
        const int32 Border = FMath::Min(FMath::Min(X,Side-1-X),FMath::Min(Y,Side-1-Y));
        if (Border<Rim) V = uint8(V * FMath::SmoothStep(0.f,float(Rim),float(Border)));
        bCovered |= V>0;
    }
    if (Time) Time->UnionMs=(FPlatformTime::Seconds()-Start)*1000.-Time->SampleMs-Time->RasterMs;
    return bCovered;
}

int32 Pick(const FCloudDrawing& Source, float WidthM, FVector2f Point, int32 Preferred)
{
    const float Units = Side / WidthM;
    const int32 X = FMath::FloorToInt(Point.X*Units + Side*.5f);
    const int32 Y = FMath::FloorToInt(Point.Y*Units + Side*.5f);
    if (X<0 || Y<0 || X>=Side || Y>=Side) return 0;
    TArray<uint8> Image, Ink;
    Ink.AddZeroed(Side*Side);
    int32 Best = 0;
    uint8 Value = 0;
    for (const auto& G : Source.Groups)
    {
        if (!G.bEnabled) continue;
        if (G.IsRibbon()) RenderRibbon(G,Units,Image,nullptr);
        else RenderGroup(G,Units,Image,Ink);
        const uint8 V = Image[Y*Side+X];
        if (V && G.Id==Preferred) return G.Id;
        if (V && V>=Value) { Best=G.Id; Value=V; }
    }
    return Best;
}
}
