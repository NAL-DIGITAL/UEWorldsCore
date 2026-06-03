// Copyright NALWorlds Team. All Rights Reserved.

#include "Heuristics/UWMaterialDensityTable.h"

namespace UWAutoLabelMaterials
{
    float GetDensityKgPerM3(const FGameplayTag& MaterialTag)
    {
        static const TMap<FName, float> Table = {
            { FName(TEXT("UW.Taxonomy.Material.Wood")),    700.f  },
            { FName(TEXT("UW.Taxonomy.Material.Stone")),   2500.f },
            { FName(TEXT("UW.Taxonomy.Material.Metal")),   7800.f },
            { FName(TEXT("UW.Taxonomy.Material.Glass")),   2500.f },
            { FName(TEXT("UW.Taxonomy.Material.Fabric")),  200.f  },
            { FName(TEXT("UW.Taxonomy.Material.Crystal")), 2700.f },
            { FName(TEXT("UW.Taxonomy.Material.Bone")),    1900.f },
            { FName(TEXT("UW.Taxonomy.Material.Ice")),     920.f  }
        };
        if (const float* Found = Table.Find(MaterialTag.GetTagName()))
        {
            return *Found;
        }
        return 1000.f;
    }
}
