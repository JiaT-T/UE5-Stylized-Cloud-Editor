#pragma once

#include "A0Path.h"

namespace G1Views
{
    inline FTransform Eye(int32 Index)
    {
        if (Index == 5) return FTransform(FRotator(15.75, 0, 0), FVector(-673000, 0, 106000));
        if (Index == 6) return FTransform(FRotator(30, 28, 0), FVector(-353000, -188000, 12000));
        return A0::View(Index);
    }

    inline float Fov(int32 Index)
    {
        return Index == 5 ? 52.f : (Index == 6 ? 76.f : A0::Fov);
    }

    inline FRotator Light(const FString& Direction)
    {
        if (Direction == TEXT("B")) return A0::SunB;
        if (Direction == TEXT("C")) return FRotator(-34, 88, 0);
        if (Direction == TEXT("D")) return FRotator(-17, -174, 0);
        return A0::SunA;
    }
}
