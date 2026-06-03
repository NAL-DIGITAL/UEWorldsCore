// Copyright NALWorlds Team. All Rights Reserved.

#include "Heuristics/UWAudioSurfaceMap.h"

namespace UWAutoLabelAudio
{
    FGameplayTag GetSurfaceTag(const FGameplayTag& MaterialTag)
    {
        static const TMap<FName, FName> Mapping = {
            { FName(TEXT("UW.Taxonomy.Material.Wood")),    FName(TEXT("UW.Audio.Surface.Wood"))   },
            { FName(TEXT("UW.Taxonomy.Material.Stone")),   FName(TEXT("UW.Audio.Surface.Stone"))  },
            { FName(TEXT("UW.Taxonomy.Material.Metal")),   FName(TEXT("UW.Audio.Surface.Metal"))  },
            { FName(TEXT("UW.Taxonomy.Material.Glass")),   FName(TEXT("UW.Audio.Surface.Glass"))  },
            { FName(TEXT("UW.Taxonomy.Material.Fabric")),  FName(TEXT("UW.Audio.Surface.Fabric")) },
            { FName(TEXT("UW.Taxonomy.Material.Ice")),     FName(TEXT("UW.Audio.Surface.Ice"))    }
        };
        if (const FName* Found = Mapping.Find(MaterialTag.GetTagName()))
        {
            return FGameplayTag::RequestGameplayTag(*Found, false);
        }
        return FGameplayTag{};
    }
}
