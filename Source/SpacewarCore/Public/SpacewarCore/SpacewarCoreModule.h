// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

// Keep SpacewarCore public domain headers free of Unreal Engine headers so the
// simulation compiles identically under CMake (GCC/Clang/MSVC) and Unreal Build Tool.
#if defined(UE_BUILD_DEBUG) || defined(UE_BUILD_DEVELOPMENT) || defined(UE_BUILD_SHIPPING) || defined(UE_BUILD_TEST)
    #include "CoreMinimal.h"
    #define SPACEWARCORE_UE_BUILD 1
#else
    #define SPACEWARCORE_API
    #define SPACEWARCORE_UE_BUILD 0
#endif
