// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class IConsoleObject;

namespace UWAutoLabelConsole
{
    void Register(TArray<IConsoleObject*>& OutHandles);
    void Unregister(TArray<IConsoleObject*>& InHandles);
}
