#include "PaintedCloudLayer.h"
#include "Async/ParallelFor.h"

namespace CloudMask
{
// Sample in layer metres. The last point of a loop is an exact copy of
// the first. Zero-length spans collapse to a disc, never a division by zero.
void Sample(const FCloudGroup& G,float WidthM,TArray<FCloudKnot>& Out)
{
    Out.Reset();
    const auto& Knots=G.Ribbon.Points;
    const int32 N=Knots.Num();
    if (!N) return;
    const bool Loop=G.Ribbon.bClosed && N>=3;
    const auto At=[&](int I) { return G.World(Knots[(I+N)%N].Position); };
    const auto Tangent=[&](int I)
    {
        if (!Loop && I==0) return At(1)-At(0);
        if (!Loop && I==N-1) return At(I)-At(I-1);
        const auto U=At(I)-At(I-1), V=At(I+1)-At(I);
        return .5f*FMath::Min(U.Size(),V.Size())*(U.GetSafeNormal()+V.GetSafeNormal());
    };
    auto& First=Out.Add_GetRef(Knots[0]);
    First.Position=At(0);
    First.Radius*=G.Scale;
    const float Texel=WidthM/Side;
    for (int I=0;I<(Loop ? N : N-1);++I)
    {
        const int J=(I+1)%N;
        const auto P=At(I), Q=At(J), A=Tangent(I), B=Tangent(J);
        // Cubic P + t*(A + t*(C + t*D)). Linear chord error is bounded
        // by max|p''| * dt^2 / 8; additionally limit spacing and width steps.
        const auto C=3.f*(Q-P)-2.f*A-B;
        const auto D=2.f*(P-Q)+A+B;
        const float Curvature=FMath::Max((2.f*C).Size(),(2.f*C+6.f*D).Size());
        const float Speed=FMath::Max3(A.Size(),B.Size(),(3.f*(Q-P)-A-B).Size());
        const float WidthSteps=FMath::Abs(Knots[I].Radius-Knots[J].Radius)*G.Scale/(2*Texel);
        const int Steps=FMath::Clamp(FMath::CeilToInt(FMath::Max3(Speed/(24*Texel),
            FMath::Sqrt(Curvature/(2*Texel)),WidthSteps)),4,2048);
        for (int K=1;K<=Steps;++K)
        {
            const float T=float(K)/Steps;
            const float Blend=T*T*(3-2*T);
            auto& V=Out.AddDefaulted_GetRef();
            V.Position=K==Steps ? Q : P+T*(A+T*(C+T*D));
            V.Radius=FMath::Lerp(Knots[I].Radius,Knots[J].Radius,Blend)*G.Scale;
            V.Strength=FMath::Lerp(Knots[I].Strength,Knots[J].Strength,Blend);
        }
    }
    if (Loop) Out.Last()=Out[0];
}

namespace
{
struct FBandSpan
{
    FVector2f P,V;
    float InvLength2,Radius,DeltaRadius,Gain,DeltaGain;
    FIntRect Bounds;

    FBandSpan(const FCloudKnot& A,const FCloudKnot& B,float Units)
    {
        P=A.Position*Units+FVector2f(.5f*Side);
        V=(B.Position-A.Position)*Units;
        InvLength2=V.SizeSquared()>1.e-8f ? 1.f/V.SizeSquared() : 0.f;
        Radius=FMath::Max(.75f,A.Radius*Units);
        const float End=FMath::Max(.75f,B.Radius*Units);
        DeltaRadius=End-Radius;
        Gain=A.Strength;
        DeltaGain=B.Strength-Gain;
        if (InvLength2==0.f)
        {
            Radius=FMath::Max(Radius,End);
            Gain=FMath::Max(Gain,B.Strength);
        }
        const float R=FMath::Max(Radius,End);
        const FVector2f Lo=P+V.ComponentMin(FVector2f::ZeroVector)-FVector2f(R);
        const FVector2f Hi=P+V.ComponentMax(FVector2f::ZeroVector)+FVector2f(R);
        Bounds=FIntRect(FMath::Max(0,FMath::FloorToInt(Lo.X)),FMath::Max(0,FMath::FloorToInt(Lo.Y)),
                        FMath::Min(Side,FMath::CeilToInt(Hi.X)),FMath::Min(Side,FMath::CeilToInt(Hi.Y)));
    }

    void Accumulate(int Y,float Feather,float* Row) const
    {
        const float Dy=Y+.5f-P.Y;
        for (int X=Bounds.Min.X; X<Bounds.Max.X; ++X)
        {
            const float Dx=X+.5f-P.X;
            const float T=FMath::Clamp((Dx*V.X+Dy*V.Y)*InvLength2,0.f,1.f);
            const float R=Radius+T*DeltaRadius;
            const float Dist2=FMath::Square(Dx-T*V.X)+FMath::Square(Dy-T*V.Y);
            if (Dist2>=R*R) continue;
            const float U=Dist2/(R*R);
            const float Edge=FMath::Min(1.f,(1.f-U)*Feather);
            const float Dome=(1.f-.71f*U)*Edge*Edge*(3.f-2.f*Edge);
            Row[X]=FMath::Max(Row[X],Dome*(Gain+T*DeltaGain));
        }
    }
};
}

void RenderRibbon(const FCloudGroup& G,float PixelsPerM,TArray<uint8>& Image,FCloudUpdateTime* Time)
{
    const double Begin=FPlatformTime::Seconds();
    TArray<FCloudKnot> Line;
    Sample(G,Side/PixelsPerM,Line);
    TArray<FBandSpan> Spans;
    for (int I=1;I<Line.Num();++I) Spans.Emplace(Line[I-1],Line[I],PixelsPerM);
    if (Line.Num()==1) Spans.Emplace(Line[0],Line[0],PixelsPerM);
    const double Sampled=FPlatformTime::Seconds();
    const float Feather=1.f/(.90f-.82f*FMath::Clamp(G.Ribbon.Hardness,0.f,1.f));
    FRandomStream Rng(G.Ribbon.Seed);
    const float SeedX=Rng.FRand()*173.f;
    const FVector2D Offset(SeedX,Rng.FRand()*173.f);
    Image.SetNumUninitialized(Side*Side);

    // Each row belongs to one worker. Only immutable data crosses threads.
    // A local, continuous height field avoids phase changes at knots or seams.
    ParallelFor(Side/32,[&](int Block)
    {
        for (int Y=Block*32;Y<(Block+1)*32;++Y)
        {
            float Row[Side]={};
            for (const auto& S:Spans)
                if (Y>=S.Bounds.Min.Y && Y<S.Bounds.Max.Y) S.Accumulate(Y,Feather,Row);
            for (int X=0;X<Side;++X)
            {
                auto& Byte=Image[Y*Side+X];
                Byte=0;
                if (Row[X]<=0) continue;
                const FVector2f P=G.Local(FVector2f(X+.5f-Side*.5f,Y+.5f-Side*.5f)/PixelsPerM);
                const float Broad=FMath::PerlinNoise2D(FVector2D(P)/920.+Offset);
                const float Small=FMath::PerlinNoise2D(FVector2D(P)/365.-Offset);
                const float Lift=FMath::Clamp(.68f+.82f*Broad+.39f*Small,.37f,1.f);
                Byte=uint8(FMath::Clamp(Row[X]*Lift,0.f,1.f)*255.f+.5f);
            }
        }
    });
    if (Time)
    {
        Time->Segments+=Spans.Num();
        Time->SampleMs+=(Sampled-Begin)*1000.;
        Time->RasterMs+=(FPlatformTime::Seconds()-Sampled)*1000.;
    }
}
}
