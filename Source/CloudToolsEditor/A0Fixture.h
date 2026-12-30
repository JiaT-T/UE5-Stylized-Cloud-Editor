#pragma once

class UWorld;
class UMaterialInterface;
class UStaticMesh;

// Both maps use the same lights, camera actors, geometry and exposure.
namespace A0Fixture
{
    void Populate(UWorld* World, UMaterialInterface* Arc, UMaterialInterface* Ground,
        UMaterialInterface* Marker, UStaticMesh* Cube);
}
