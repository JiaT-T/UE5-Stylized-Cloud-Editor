#pragma once

#include "CoreMinimal.h"

class UVolumetricCloudComponent;

// Only the A0 fixture is tagged. Never modify a user's other cloud components.
namespace G0Probe
{
    inline constexpr TCHAR Tag[] = TEXT("StylizedCloud.G0");
    inline constexpr TCHAR MaskName[] = TEXT("G0Mask");
    inline constexpr TCHAR Native[] = TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst");

    STYLIZEDCLOUDRUNTIME_API bool Apply(UVolumetricCloudComponent& Cloud, const FString& Mode);
}
