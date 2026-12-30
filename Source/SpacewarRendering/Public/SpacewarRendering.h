// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogSpacewarRendering, Log, All);

class FSpacewarRenderingModule : public IModuleInterface
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;
};
