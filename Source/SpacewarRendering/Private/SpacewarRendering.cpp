// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarRendering.h"
#include "Misc/Paths.h"
#include "ShaderCore.h"

DEFINE_LOG_CATEGORY(LogSpacewarRendering);

void FSpacewarRenderingModule::StartupModule()
{
    const FString ProjectShaderDir = FPaths::Combine(FPaths::ProjectDir(), TEXT("Shaders"));
    if (FPaths::DirectoryExists(ProjectShaderDir))
    {
        AddShaderSourceDirectoryMapping(TEXT("/Project/SPACEWAR"), ProjectShaderDir);
        UE_LOG(LogSpacewarRendering, Log, TEXT("Mapped virtual shader path /Project/SPACEWAR -> %s"), *ProjectShaderDir);
    }
    else
    {
        UE_LOG(LogSpacewarRendering, Warning, TEXT("Shader directory not found at %s"), *ProjectShaderDir);
    }
}

void FSpacewarRenderingModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FSpacewarRenderingModule, SpacewarRendering);
