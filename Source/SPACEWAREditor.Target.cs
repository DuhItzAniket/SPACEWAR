// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

using UnrealBuildTool;
using System.Collections.Generic;

public class SPACEWAREditorTarget : TargetRules
{
    public SPACEWAREditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        CppStandard = CppStandardVersion.Cpp20;

        ExtraModuleNames.AddRange(new string[]
        {
            "SpacewarCore",
            "SpacewarRendering",
            "Spacewar"
        });
    }
}
