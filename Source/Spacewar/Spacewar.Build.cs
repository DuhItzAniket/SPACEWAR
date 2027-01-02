// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

using UnrealBuildTool;

public class Spacewar : ModuleRules
{
    public Spacewar(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        bUseUnity = false; // small helpers in different files share names

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "ApplicationCore",
            "EnhancedInput",
            "RenderCore",
            "AudioMixer",
            "SpacewarCore",
            "SpacewarRendering"
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
        });
    }
}
