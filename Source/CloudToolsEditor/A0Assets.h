#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;

namespace A0Assets
{
    bool Save(UObject* Asset);
    UMaterialInterface* MakeProbes();
    UMaterialInterface* MakeSurface(const TCHAR* Name, FLinearColor Color);
}
