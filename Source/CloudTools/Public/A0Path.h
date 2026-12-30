#pragma once

#include "CoreMinimal.h"

namespace A0
{
    inline constexpr float Fov = 68.f;
    inline constexpr int32 Frames = 360;
    inline const FRotator SunA(-38, 34, 0);
    inline const FRotator SunB(-19, 157, 0);

    inline FString OutputRoot(const TCHAR* Gate = TEXT("G0"))
    {
        FString Run;
        FParse::Value(FCommandLine::Get(), TEXT("A0Run="), Run);
        for (TCHAR C : Run)
        {
            if (!FChar::IsAlnum(C) && C != '_' && C != '-') return FPaths::ProjectSavedDir() / Gate;
        }
        return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / Gate / Run);
    }

    // UE centimetres. View 4 deliberately sees more than one mask period.
    inline FTransform View(int32 Index)
    {
        switch (Index)
        {
        case 1: return FTransform(FRotator(11, 0, 0), FVector(-680000, 0, 16000));
        case 2: return FTransform(FRotator(-11, 55, 0), FVector(-385000, -550000, 310000));
        case 3: return FTransform(FRotator(-90, 0, 0), FVector(0, 0, 1120000));
        default: return FTransform(FRotator(-90, 0, 0), FVector(0, 0, 2700000));
        }
    }

    // One continuous ascent. Aim toward the layer even when passing overhead.
    inline FTransform Route(double Frame)
    {
        const double T = Frame / (Frames - 1);
        const double U = 0.5 - 0.5 * FMath::Cos(UE_DOUBLE_PI * T);
        const double Angle = 1.65 * FMath::Sin(UE_DOUBLE_PI * U);
        const double R = 680000 * FMath::Cos(U * UE_DOUBLE_HALF_PI);
        const FVector Eye(-R * FMath::Cos(Angle), -R * FMath::Sin(Angle), 16000 + 1104000 * U * U);
        const FVector Focus(0, 0, FMath::Lerp(148000., 188000., U));
        return FTransform(FRotator((Focus - Eye).Rotation().Pitch, FMath::RadiansToDegrees(Angle), 0), Eye);
    }
}
