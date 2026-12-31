// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarHullAssembler.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Spacewar.h"
#include "SpacewarMaterialLibrary.h"

namespace
{
struct FHullAssetBundle
{
    UStaticMesh* Cube = nullptr;
    UStaticMesh* Cylinder = nullptr;
    UStaticMesh* Sphere = nullptr;
    UStaticMesh* Cone = nullptr;

    UMaterialInterface* HullMat = nullptr;
    UMaterialInterface* DeckMat = nullptr;
    UMaterialInterface* EmissiveMat = nullptr;
    UMaterialInterface* GlassMat = nullptr;
    UMaterialInterface* ShieldMat = nullptr;

    bool bAuthoredHull = false;
    bool bAuthoredDeck = false;
    bool bAuthoredEmissive = false;
    bool bAuthoredGlass = false;
    bool bFallbackShield = false;
};

FHullAssetBundle LoadHullAssets()
{
    FHullAssetBundle B;
    B.Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    B.Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    B.Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    B.Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));

    bool bFallbackHull = true;
    bool bFallbackDeck = true;
    bool bFallbackEmissive = true;
    bool bFallbackGlass = true;
    bool bFallbackShield = true;

    B.HullMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(ESpacewarMaterialSlot::InteriorHull, true, bFallbackHull);
    B.DeckMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(ESpacewarMaterialSlot::InteriorDeck, true, bFallbackDeck);
    B.EmissiveMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(ESpacewarMaterialSlot::InteriorEmissive, true, bFallbackEmissive);
    B.GlassMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(ESpacewarMaterialSlot::InteriorGlass, true, bFallbackGlass);
    B.ShieldMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(ESpacewarMaterialSlot::Atmosphere, true, bFallbackShield);

    UMaterialInterface* DefaultFallback = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
    if (!B.HullMat) B.HullMat = DefaultFallback;
    if (!B.DeckMat) B.DeckMat = DefaultFallback;
    if (!B.EmissiveMat) B.EmissiveMat = DefaultFallback;
    if (!B.GlassMat) B.GlassMat = B.HullMat;

    B.bAuthoredHull = !bFallbackHull && B.HullMat != nullptr;
    B.bAuthoredDeck = !bFallbackDeck && B.DeckMat != nullptr;
    B.bAuthoredEmissive = !bFallbackEmissive && B.EmissiveMat != nullptr;
    B.bAuthoredGlass = !bFallbackGlass && B.GlassMat != nullptr;
    B.bFallbackShield = bFallbackShield;
    return B;
}

enum class EHullPartMat : uint8
{
    Hull,
    Deck,
    Emissive,
    Glass
};

UMaterialInstanceDynamic* MakePartMID(
    AActor* Owner,
    const FHullAssetBundle& Assets,
    EHullPartMat MatKind,
    const FLinearColor& Color,
    float Metallic,
    float Roughness,
    float EmissiveIntensity = 1.0f)
{
    UMaterialInterface* Base = Assets.HullMat;
    bool bIsAuthoredEmissive = Assets.bAuthoredEmissive;
    if (MatKind == EHullPartMat::Deck) Base = Assets.DeckMat;
    else if (MatKind == EHullPartMat::Emissive) Base = Assets.EmissiveMat;
    else if (MatKind == EHullPartMat::Glass) Base = Assets.GlassMat;

    if (!Base || !Owner)
    {
        return nullptr;
    }

    UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Owner);
    if (!MID)
    {
        return nullptr;
    }

    const FLinearColor EffectiveCol = (MatKind == EHullPartMat::Emissive && !bIsAuthoredEmissive)
        ? FLinearColor(Color.R * EmissiveIntensity, Color.G * EmissiveIntensity, Color.B * EmissiveIntensity, Color.A)
        : Color;

    MID->SetVectorParameterValue(TEXT("Color"), EffectiveCol);
    if (MatKind == EHullPartMat::Hull || MatKind == EHullPartMat::Deck)
    {
        MID->SetScalarParameterValue(TEXT("Metallic"), Metallic);
        MID->SetScalarParameterValue(TEXT("Roughness"), Roughness);
        MID->SetScalarParameterValue(TEXT("PanelScale"), 0.0085f);
    }
    else if (MatKind == EHullPartMat::Emissive)
    {
        MID->SetScalarParameterValue(TEXT("EmissiveIntensity"), EmissiveIntensity);
        MID->SetScalarParameterValue(TEXT("ScanlineDensity"), 4.0f);
        MID->SetScalarParameterValue(TEXT("PulseSpeed"), 0.0f);
    }
    else if (MatKind == EHullPartMat::Glass)
    {
        MID->SetScalarParameterValue(TEXT("Opacity"), 0.24f);
        MID->SetScalarParameterValue(TEXT("BaseOpacity"), 0.24f);
        MID->SetScalarParameterValue(TEXT("FresnelOpacity"), 0.56f);
        MID->SetScalarParameterValue(TEXT("SpecularTint"), 0.70f);
    }
    return MID;
}

UStaticMeshComponent* SpawnHullMeshPart(
    AActor* Owner,
    USceneComponent* Parent,
    UStaticMesh* MeshAsset,
    const FString& NameHint,
    const FVector& RelLocCm,
    const FRotator& RelRot,
    const FVector& RelScale,
    UMaterialInstanceDynamic* MID,
    bool bCastShadow = true)
{
    if (!Owner || !Parent || !MeshAsset)
    {
        return nullptr;
    }

    UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(
        Owner,
        MakeUniqueObjectName(Owner, UStaticMeshComponent::StaticClass(), FName(*NameHint)));
    if (!Comp)
    {
        return nullptr;
    }

    Comp->SetupAttachment(Parent);
    Comp->SetStaticMesh(MeshAsset);
    Comp->SetRelativeLocation(RelLocCm);
    Comp->SetRelativeRotation(RelRot);
    Comp->SetRelativeScale3D(RelScale);
    Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Comp->SetCastShadow(bCastShadow);
    Comp->bReceivesDecals = false;
    if (MID)
    {
        Comp->SetMaterial(0, MID);
    }

    if (Owner->GetWorld())
    {
        Comp->RegisterComponent();
    }
    return Comp;
}

UStaticMeshComponent* AddHullBox(
    AActor* Owner,
    USceneComponent* Parent,
    const FHullAssetBundle& Assets,
    FSpacewarHullVisualRefs& Refs,
    const FString& NameHint,
    const FVector& MinCm,
    const FVector& MaxCm,
    const FRotator& RelRot,
    EHullPartMat MatKind,
    const FLinearColor& Color,
    float Metallic = 0.34f,
    float Roughness = 0.48f,
    float EmissiveIntensity = 1.0f,
    UMaterialInstanceDynamic** OutMID = nullptr,
    bool bTrackArmor = false)
{
    const FVector Center = (MinCm + MaxCm) * 0.5;
    const FVector Size = MaxCm - MinCm;
    const FVector Scale(
        FMath::Max(0.01, FMath::Abs(Size.X) / 100.0),
        FMath::Max(0.01, FMath::Abs(Size.Y) / 100.0),
        FMath::Max(0.01, FMath::Abs(Size.Z) / 100.0));

    UMaterialInstanceDynamic* MID = MakePartMID(Owner, Assets, MatKind, Color, Metallic, Roughness, EmissiveIntensity);
    const bool bShadow = (MatKind != EHullPartMat::Glass && MatKind != EHullPartMat::Emissive);
    UStaticMeshComponent* Comp = SpawnHullMeshPart(Owner, Parent, Assets.Cube, NameHint, Center, RelRot, Scale, MID, bShadow);
    if (!Comp)
    {
        return nullptr;
    }

    if (OutMID)
    {
        *OutMID = MID;
    }
    if (bTrackArmor && MID)
    {
        Refs.HullArmorMIDs.Add(MID);
    }

    if (MatKind == EHullPartMat::Glass)
    {
        Refs.GlassMeshes.Add(Comp);
    }
    else if (MatKind == EHullPartMat::Emissive)
    {
        Refs.EmissiveMeshes.Add(Comp);
    }
    else
    {
        Refs.StructuralMeshes.Add(Comp);
    }
    ++Refs.TotalMeshCount;
    return Comp;
}

UStaticMeshComponent* AddHullCylinder(
    AActor* Owner,
    USceneComponent* Parent,
    const FHullAssetBundle& Assets,
    FSpacewarHullVisualRefs& Refs,
    const FString& NameHint,
    const FVector& CenterCm,
    float RadiusCm,
    float LengthCm,
    const FRotator& RelRot,
    EHullPartMat MatKind,
    const FLinearColor& Color,
    float Metallic = 0.50f,
    float Roughness = 0.42f,
    float EmissiveIntensity = 1.0f,
    UMaterialInstanceDynamic** OutMID = nullptr,
    bool bTrackArmor = false)
{
    const float XYScale = FMath::Max(0.01f, RadiusCm / 50.0f);
    const float ZScale = FMath::Max(0.01f, LengthCm / 100.0f);
    UMaterialInstanceDynamic* MID = MakePartMID(Owner, Assets, MatKind, Color, Metallic, Roughness, EmissiveIntensity);
    const bool bShadow = (MatKind != EHullPartMat::Glass && MatKind != EHullPartMat::Emissive);
    UStaticMeshComponent* Comp = SpawnHullMeshPart(Owner, Parent, Assets.Cylinder, NameHint, CenterCm, RelRot, FVector(XYScale, XYScale, ZScale), MID, bShadow);
    if (!Comp)
    {
        return nullptr;
    }

    if (OutMID)
    {
        *OutMID = MID;
    }
    if (bTrackArmor && MID)
    {
        Refs.HullArmorMIDs.Add(MID);
    }

    if (MatKind == EHullPartMat::Emissive)
    {
        Refs.EmissiveMeshes.Add(Comp);
    }
    else
    {
        Refs.StructuralMeshes.Add(Comp);
    }
    ++Refs.TotalMeshCount;
    return Comp;
}

UStaticMeshComponent* AddHullSphere(
    AActor* Owner,
    USceneComponent* Parent,
    const FHullAssetBundle& Assets,
    FSpacewarHullVisualRefs& Refs,
    const FString& NameHint,
    const FVector& CenterCm,
    const FVector& RadiusCm,
    EHullPartMat MatKind,
    const FLinearColor& Color,
    float Metallic = 0.35f,
    float Roughness = 0.46f,
    float EmissiveIntensity = 1.0f)
{
    const FVector Scale(
        FMath::Max(0.01, RadiusCm.X / 50.0),
        FMath::Max(0.01, RadiusCm.Y / 50.0),
        FMath::Max(0.01, RadiusCm.Z / 50.0));
    UMaterialInstanceDynamic* MID = MakePartMID(Owner, Assets, MatKind, Color, Metallic, Roughness, EmissiveIntensity);
    const bool bShadow = (MatKind != EHullPartMat::Emissive);
    UStaticMeshComponent* Comp = SpawnHullMeshPart(Owner, Parent, Assets.Sphere, NameHint, CenterCm, FRotator::ZeroRotator, Scale, MID, bShadow);
    if (!Comp)
    {
        return nullptr;
    }

    if (MatKind == EHullPartMat::Emissive)
    {
        Refs.EmissiveMeshes.Add(Comp);
    }
    else
    {
        Refs.StructuralMeshes.Add(Comp);
    }
    ++Refs.TotalMeshCount;
    return Comp;
}

UPointLightComponent* AddHullPointLight(
    AActor* Owner,
    USceneComponent* Parent,
    const FString& NameHint,
    const FVector& RelLocCm,
    const FLinearColor& Color,
    float Intensity,
    float AttenuationRadius)
{
    if (!Owner || !Parent)
    {
        return nullptr;
    }

    UPointLightComponent* Light = NewObject<UPointLightComponent>(
        Owner,
        MakeUniqueObjectName(Owner, UPointLightComponent::StaticClass(), FName(*NameHint)));
    if (!Light)
    {
        return nullptr;
    }

    Light->SetupAttachment(Parent);
    Light->SetRelativeLocation(RelLocCm);
    Light->SetLightColor(Color);
    Light->SetIntensity(Intensity);
    Light->SetAttenuationRadius(AttenuationRadius);
    Light->SetCastShadows(false);
    if (Owner->GetWorld())
    {
        Light->RegisterComponent();
    }
    return Light;
}
} // namespace

void USpacewarHullAssembler::ClearHullAssembly(FSpacewarHullVisualRefs& Refs)
{
    for (UStaticMeshComponent* Comp : Refs.StructuralMeshes)
    {
        if (IsValid(Comp)) Comp->DestroyComponent();
    }
    for (UStaticMeshComponent* Comp : Refs.EmissiveMeshes)
    {
        if (IsValid(Comp)) Comp->DestroyComponent();
    }
    for (UStaticMeshComponent* Comp : Refs.GlassMeshes)
    {
        if (IsValid(Comp)) Comp->DestroyComponent();
    }
    if (IsValid(Refs.ShieldShellMesh))
    {
        Refs.ShieldShellMesh->DestroyComponent();
    }
    if (IsValid(Refs.ThrusterLight))
    {
        Refs.ThrusterLight->DestroyComponent();
    }
    if (IsValid(Refs.PortNavLight))
    {
        Refs.PortNavLight->DestroyComponent();
    }
    if (IsValid(Refs.StarboardNavLight))
    {
        Refs.StarboardNavLight->DestroyComponent();
    }
    if (IsValid(Refs.HullAssemblyRoot))
    {
        Refs.HullAssemblyRoot->DestroyComponent();
    }

    Refs = FSpacewarHullVisualRefs{};
}

bool USpacewarHullAssembler::BuildKestrel7Exterior(AActor* Owner, USceneComponent* Root, FSpacewarHullVisualRefs& OutRefs)
{
    if (!Owner || !Root || Owner->HasAnyFlags(RF_ClassDefaultObject))
    {
        return false;
    }

    ClearHullAssembly(OutRefs);

    const FHullAssetBundle Assets = LoadHullAssets();
    if (!Assets.Cube || !Assets.Cylinder || !Assets.Cone || !Assets.Sphere)
    {
        UE_LOG(LogSpacewar, Warning, TEXT("USpacewarHullAssembler: Engine BasicShapes unavailable for MV Kestrel-7."));
        return false;
    }

    USceneComponent* AssemblyRoot = NewObject<USceneComponent>(
        Owner,
        MakeUniqueObjectName(Owner, USceneComponent::StaticClass(), TEXT("Kestrel7_HullAssemblyRoot")));
    if (!AssemblyRoot)
    {
        return false;
    }

    AssemblyRoot->SetupAttachment(Root);
    AssemblyRoot->SetUsingAbsoluteScale(true);
    AssemblyRoot->SetRelativeLocation(FVector::ZeroVector);
    AssemblyRoot->SetRelativeRotation(FRotator::ZeroRotator);
    AssemblyRoot->SetRelativeScale3D(FVector::OneVector);
    if (Owner->GetWorld())
    {
        AssemblyRoot->RegisterComponent();
    }

    OutRefs.HullAssemblyRoot = AssemblyRoot;
    OutRefs.bUsingAuthoredPbrMaterials = Assets.bAuthoredHull && Assets.bAuthoredDeck && Assets.bAuthoredEmissive;
    OutRefs.bUsingAuthoredGlass = Assets.bAuthoredGlass;

    // Industrial Celestial Cartography MV Kestrel-7 palette
    const FLinearColor kCeramicHull(0.42f, 0.44f, 0.47f, 1.0f);
    const FLinearColor kMatteSlate(0.18f, 0.21f, 0.26f, 1.0f);
    const FLinearColor kHeatShield(0.12f, 0.13f, 0.15f, 1.0f);
    const FLinearColor kSurveyOchre(0.86f, 0.56f, 0.14f, 1.0f);
    const FLinearColor kPropellantChalk(0.76f, 0.78f, 0.80f, 1.0f);
    const FLinearColor kCanopyGlass(0.08f, 0.20f, 0.26f, 0.24f);
    const FLinearColor kAmberRadiator(0.98f, 0.58f, 0.14f, 1.0f);
    const FLinearColor kHelionPlume(0.26f, 0.90f, 1.0f, 1.0f);
    const FLinearColor kPortNavRed(1.0f, 0.14f, 0.10f, 1.0f);
    const FLinearColor kStbdNavGreen(0.14f, 0.98f, 0.42f, 1.0f);
    const FLinearColor kLidarTeal(0.22f, 0.92f, 0.86f, 1.0f);

    const FRotator AlongX(90.0f, 0.0f, 0.0f);

    // 1. Faceted ceramic-titanium fuselage nose, mid-body spine & ceramic heat-shield keel.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_MainFuselage"), FVector(-340.0, -142.0, -72.0), FVector(235.0, 142.0, 92.0), FRotator::ZeroRotator, EHullPartMat::Hull, kCeramicHull, 0.30f, 0.52f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_VentralKeel"), FVector(-310.0, -108.0, -112.0), FVector(265.0, 108.0, -70.0), FRotator::ZeroRotator, EHullPartMat::Deck, kHeatShield, 0.58f, 0.46f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_NoseSection"), FVector(230.0, -112.0, -74.0), FVector(438.0, 112.0, 32.0), FRotator::ZeroRotator, EHullPartMat::Hull, kCeramicHull, 0.30f, 0.52f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_NoseProw"), FVector(425.0, -72.0, -64.0), FVector(545.0, 72.0, 18.0), FRotator(-11.0f, 0.0f, 0.0f), EHullPartMat::Hull, kMatteSlate, 0.38f, 0.48f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_NoseCheekPort"), FVector(220.0, -148.0, -60.0), FVector(455.0, -96.0, 38.0), FRotator(0.0f, 11.0f, 0.0f), EHullPartMat::Hull, kMatteSlate, 0.36f, 0.50f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_NoseCheekStbd"), FVector(220.0, 96.0, -60.0), FVector(455.0, 148.0, 38.0), FRotator(0.0f, -11.0f, 0.0f), EHullPartMat::Hull, kMatteSlate, 0.36f, 0.50f);

    // Forward Cartographic Lidar sensor mast & teal lens.
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_LidarMast"), FVector(535.0, 0.0, -44.0), 11.0f, 108.0f, AlongX, EHullPartMat::Deck, kMatteSlate, 0.65f, 0.38f);
    AddHullSphere(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_LidarLens"), FVector(590.0, 0.0, -44.0), FVector(12.0, 12.0, 12.0), EHullPartMat::Emissive, kLidarTeal, 0.2f, 0.2f, 2.2f);

    // 2. Armored cockpit canopy frame + translucent tinted glass.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_CanopyBrow"), FVector(172.0, -98.0, 94.0), FVector(238.0, 98.0, 116.0), FRotator::ZeroRotator, EHullPartMat::Hull, kMatteSlate, 0.42f, 0.46f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_CanopyMullionPort"), FVector(228.0, -94.0, 32.0), FVector(404.0, -78.0, 106.0), FRotator(-24.0f, 0.0f, 0.0f), EHullPartMat::Hull, kMatteSlate, 0.42f, 0.46f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_CanopyMullionStbd"), FVector(228.0, 78.0, 32.0), FVector(404.0, 94.0, 106.0), FRotator(-24.0f, 0.0f, 0.0f), EHullPartMat::Hull, kMatteSlate, 0.42f, 0.46f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_CanopyCenterStrut"), FVector(232.0, -8.0, 36.0), FVector(402.0, 8.0, 106.0), FRotator(-24.0f, 0.0f, 0.0f), EHullPartMat::Hull, kMatteSlate, 0.42f, 0.46f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_CanopyGlassMain"), FVector(232.0, -84.0, 34.0), FVector(398.0, 84.0, 102.0), FRotator(-24.0f, 0.0f, 0.0f), EHullPartMat::Glass, kCanopyGlass);

    // 3. Swept port/starboard delta wings + survey ochre trim + wingtip winglets & red/green nav strobes.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_WingRootPort"), FVector(-275.0, -305.0, -34.0), FVector(85.0, -138.0, 14.0), FRotator(0.0f, 0.0f, -3.0f), EHullPartMat::Hull, kCeramicHull, 0.30f, 0.52f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_WingRootStbd"), FVector(-275.0, 138.0, -34.0), FVector(85.0, 305.0, 14.0), FRotator(0.0f, 0.0f, 3.0f), EHullPartMat::Hull, kCeramicHull, 0.30f, 0.52f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_DeltaWingPort"), FVector(-345.0, -518.0, -32.0), FVector(-35.0, -280.0, 6.0), FRotator(0.0f, -24.0f, -5.0f), EHullPartMat::Hull, kMatteSlate, 0.36f, 0.50f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_DeltaWingStbd"), FVector(-345.0, 280.0, -32.0), FVector(-35.0, 518.0, 6.0), FRotator(0.0f, 24.0f, 5.0f), EHullPartMat::Hull, kMatteSlate, 0.36f, 0.50f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_WingStripePort"), FVector(-220.0, -430.0, 5.0), FVector(-155.0, -155.0, 16.0), FRotator(0.0f, -12.0f, -4.0f), EHullPartMat::Hull, kSurveyOchre, 0.24f, 0.56f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_WingStripeStbd"), FVector(-220.0, 155.0, 5.0), FVector(-155.0, 430.0, 16.0), FRotator(0.0f, 12.0f, 4.0f), EHullPartMat::Hull, kSurveyOchre, 0.24f, 0.56f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_WingletPort"), FVector(-375.0, -534.0, -38.0), FVector(-225.0, -514.0, 54.0), FRotator(0.0f, 0.0f, -14.0f), EHullPartMat::Hull, kCeramicHull, 0.30f, 0.52f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_WingletStbd"), FVector(-375.0, 514.0, -38.0), FVector(-225.0, 534.0, 54.0), FRotator(0.0f, 0.0f, 14.0f), EHullPartMat::Hull, kCeramicHull, 0.30f, 0.52f);

    // Wingtip red (port) and green (starboard) navigation strobes.
    AddHullSphere(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_NavStrobePort"), FVector(-305.0, -536.0, 14.0), FVector(12.0, 12.0, 12.0), EHullPartMat::Emissive, kPortNavRed, 0.1f, 0.2f, 3.6f);
    AddHullSphere(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_NavStrobeStbd"), FVector(-305.0, 536.0, 14.0), FVector(12.0, 12.0, 12.0), EHullPartMat::Emissive, kStbdNavGreen, 0.1f, 0.2f, 3.6f);
    OutRefs.PortNavLight = AddHullPointLight(Owner, AssemblyRoot, TEXT("K7_PortNavLight"), FVector(-305.0, -552.0, 16.0), kPortNavRed, 1600.0f, 420.0f);
    OutRefs.StarboardNavLight = AddHullPointLight(Owner, AssemblyRoot, TEXT("K7_StbdNavLight"), FVector(-305.0, 552.0, 16.0), kStbdNavGreen, 1600.0f, 420.0f);

    // 4. Dorsal amber thermal radiator fins (canted V-array brightening dynamically on overheat).
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_RadiatorSpine"), FVector(-295.0, -36.0, 92.0), FVector(45.0, 36.0, 118.0), FRotator::ZeroRotator, EHullPartMat::Deck, kMatteSlate, 0.62f, 0.42f);
    auto AddRadiatorFin = [&](const FString& Name, const FVector& MinCm, const FVector& MaxCm, const FRotator& Rot)
    {
        UMaterialInstanceDynamic* FinMID = nullptr;
        UStaticMeshComponent* FinComp = AddHullBox(
            Owner, AssemblyRoot, Assets, OutRefs, Name, MinCm, MaxCm, Rot,
            EHullPartMat::Emissive, kAmberRadiator, 0.25f, 0.30f, 1.55f, &FinMID);
        if (FinComp)
        {
            OutRefs.RadiatorFinMeshes.Add(FinComp);
        }
        if (FinMID)
        {
            OutRefs.RadiatorFinMIDs.Add(FinMID);
        }
    };
    AddRadiatorFin(TEXT("K7_RadiatorFinPortOuter"), FVector(-275.0, -142.0, 108.0), FVector(-15.0, -126.0, 198.0), FRotator(0.0f, 0.0f, -34.0f));
    AddRadiatorFin(TEXT("K7_RadiatorFinStbdOuter"), FVector(-275.0, 126.0, 108.0), FVector(-15.0, 142.0, 198.0), FRotator(0.0f, 0.0f, 34.0f));
    AddRadiatorFin(TEXT("K7_RadiatorFinPortInner"), FVector(-250.0, -76.0, 112.0), FVector(-35.0, -64.0, 174.0), FRotator(0.0f, 0.0f, -22.0f));
    AddRadiatorFin(TEXT("K7_RadiatorFinStbdInner"), FVector(-250.0, 64.0, 112.0), FVector(-35.0, 76.0, 174.0), FRotator(0.0f, 0.0f, 22.0f));

    // 5. Exposed spherical propellant tanks nested aft of wing roots.
    AddHullSphere(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_PropellantTankPort"), FVector(-185.0, -162.0, -34.0), FVector(52.0, 52.0, 52.0), EHullPartMat::Hull, kPropellantChalk, 0.22f, 0.50f);
    AddHullSphere(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_PropellantTankStbd"), FVector(-185.0, 162.0, -34.0), FVector(52.0, 52.0, 52.0), EHullPartMat::Hull, kPropellantChalk, 0.22f, 0.50f);

    // 6. Ventral docking collar & airlock hatch ring.
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_VentralDockingRing"), FVector(-135.0, 0.0, -122.0), 66.0f, 24.0f, FRotator::ZeroRotator, EHullPartMat::Hull, kSurveyOchre, 0.42f, 0.48f);
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_VentralDockingHatch"), FVector(-135.0, 0.0, -127.0), 50.0f, 16.0f, FRotator::ZeroRotator, EHullPartMat::Deck, kHeatShield, 0.65f, 0.40f);

    // 7. Twin Helion engine nacelles + nozzles + dynamic glowing plasma plumes.
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_NacellePort"), FVector(-255.0, -238.0, -16.0), 60.0f, 280.0f, AlongX, EHullPartMat::Hull, kMatteSlate, 0.48f, 0.42f);
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_NacelleStbd"), FVector(-255.0, 238.0, -16.0), 60.0f, 280.0f, AlongX, EHullPartMat::Hull, kMatteSlate, 0.48f, 0.42f);
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_NozzleBellPort"), FVector(-405.0, -238.0, -16.0), 52.0f, 44.0f, AlongX, EHullPartMat::Deck, kHeatShield, 0.72f, 0.36f);
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_NozzleBellStbd"), FVector(-405.0, 238.0, -16.0), 52.0f, 44.0f, AlongX, EHullPartMat::Deck, kHeatShield, 0.72f, 0.36f);
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_IntakeCollarPort"), FVector(-118.0, -238.0, -16.0), 64.0f, 18.0f, AlongX, EHullPartMat::Hull, kSurveyOchre, 0.34f, 0.48f);
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_IntakeCollarStbd"), FVector(-118.0, 238.0, -16.0), 64.0f, 18.0f, AlongX, EHullPartMat::Hull, kSurveyOchre, 0.34f, 0.48f);

    // Plasma plumes: UE BasicShapes/Cone has wide base at Z=-50, sharp apex at Z=+50;
    // Pitch=+90 deg maps local +Z to -X (apex tapering aft) and wide base flush at the engine nozzle bell.
    const FRotator PlumeAftRot(90.0f, 0.0f, 0.0f);
    OutRefs.BasePlumeScale = FVector(0.86, 0.86, 2.20);
    OutRefs.BaseLeftPlumeNozzleCm = FVector(-422.0, -238.0, -16.0);
    OutRefs.BaseRightPlumeNozzleCm = FVector(-422.0, 238.0, -16.0);

    UMaterialInstanceDynamic* LeftPlumeMID = MakePartMID(Owner, Assets, EHullPartMat::Emissive, kHelionPlume, 0.1f, 0.2f, 3.2f);
    UMaterialInstanceDynamic* RightPlumeMID = MakePartMID(Owner, Assets, EHullPartMat::Emissive, kHelionPlume, 0.1f, 0.2f, 3.2f);
    OutRefs.LeftPlumeMID = LeftPlumeMID;
    OutRefs.RightPlumeMID = RightPlumeMID;

    const FVector InitLeftPlumePos = OutRefs.BaseLeftPlumeNozzleCm - FVector(OutRefs.BasePlumeScale.Z * 50.0, 0.0, 0.0);
    const FVector InitRightPlumePos = OutRefs.BaseRightPlumeNozzleCm - FVector(OutRefs.BasePlumeScale.Z * 50.0, 0.0, 0.0);
    OutRefs.LeftPlumeMesh = SpawnHullMeshPart(Owner, AssemblyRoot, Assets.Cone, TEXT("K7_HelionPlumeLeft"), InitLeftPlumePos, PlumeAftRot, OutRefs.BasePlumeScale, LeftPlumeMID, false);
    OutRefs.RightPlumeMesh = SpawnHullMeshPart(Owner, AssemblyRoot, Assets.Cone, TEXT("K7_HelionPlumeRight"), InitRightPlumePos, PlumeAftRot, OutRefs.BasePlumeScale, RightPlumeMID, false);
    if (OutRefs.LeftPlumeMesh)
    {
        OutRefs.EmissiveMeshes.Add(OutRefs.LeftPlumeMesh);
        ++OutRefs.TotalMeshCount;
    }
    if (OutRefs.RightPlumeMesh)
    {
        OutRefs.EmissiveMeshes.Add(OutRefs.RightPlumeMesh);
        ++OutRefs.TotalMeshCount;
    }

    OutRefs.ThrusterLight = AddHullPointLight(Owner, AssemblyRoot, TEXT("K7_ThrusterPlumeLight"), FVector(-470.0, 0.0, -16.0), kHelionPlume, 5500.0f, 1800.0f);

    // 8. RCS vernier thruster pods (fore nose cheeks + aft wing pods).
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_RcsForePort"), FVector(320.0, -156.0, -14.0), FVector(370.0, -126.0, 14.0), FRotator::ZeroRotator, EHullPartMat::Deck, kHeatShield, 0.65f, 0.40f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_RcsForeStbd"), FVector(320.0, 126.0, -14.0), FVector(370.0, 156.0, 14.0), FRotator::ZeroRotator, EHullPartMat::Deck, kHeatShield, 0.65f, 0.40f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_RcsAftPort"), FVector(-310.0, -458.0, -24.0), FVector(-262.0, -424.0, 2.0), FRotator::ZeroRotator, EHullPartMat::Deck, kHeatShield, 0.65f, 0.40f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("K7_RcsAftStbd"), FVector(-310.0, 424.0, -24.0), FVector(-262.0, 458.0, 2.0), FRotator::ZeroRotator, EHullPartMat::Deck, kHeatShield, 0.65f, 0.40f);

    UpdateKestrel7Thrusters(OutRefs, 0.25f, 1.0f, false);

    UE_LOG(LogSpacewar, Log, TEXT("USpacewarHullAssembler built MV Kestrel-7 exterior (%d meshes, authoredPbr=%s, authoredGlass=%s)"),
        OutRefs.TotalMeshCount,
        OutRefs.bUsingAuthoredPbrMaterials ? TEXT("yes") : TEXT("fallback"),
        OutRefs.bUsingAuthoredGlass ? TEXT("yes") : TEXT("fallback"));

    return true;
}

bool USpacewarHullAssembler::BuildDartInterceptorExterior(AActor* Owner, USceneComponent* Root, FSpacewarHullVisualRefs& OutRefs)
{
    if (!Owner || !Root || Owner->HasAnyFlags(RF_ClassDefaultObject))
    {
        return false;
    }

    ClearHullAssembly(OutRefs);

    const FHullAssetBundle Assets = LoadHullAssets();
    if (!Assets.Cube || !Assets.Cylinder || !Assets.Cone || !Assets.Sphere)
    {
        UE_LOG(LogSpacewar, Warning, TEXT("USpacewarHullAssembler: Engine BasicShapes unavailable for Class-II Dart Interceptor."));
        return false;
    }

    USceneComponent* AssemblyRoot = NewObject<USceneComponent>(
        Owner,
        MakeUniqueObjectName(Owner, USceneComponent::StaticClass(), TEXT("DartInterceptor_HullAssemblyRoot")));
    if (!AssemblyRoot)
    {
        return false;
    }

    AssemblyRoot->SetupAttachment(Root);
    AssemblyRoot->SetUsingAbsoluteScale(true);
    AssemblyRoot->SetRelativeLocation(FVector::ZeroVector);
    AssemblyRoot->SetRelativeRotation(FRotator::ZeroRotator);
    AssemblyRoot->SetRelativeScale3D(FVector::OneVector);
    if (Owner->GetWorld())
    {
        AssemblyRoot->RegisterComponent();
    }

    OutRefs.HullAssemblyRoot = AssemblyRoot;
    OutRefs.bUsingAuthoredPbrMaterials = Assets.bAuthoredHull && Assets.bAuthoredDeck && Assets.bAuthoredEmissive;
    OutRefs.bUsingAuthoredGlass = Assets.bAuthoredGlass;

    const FLinearColor kDartTitanium(0.46f, 0.50f, 0.56f, 1.0f);
    const FLinearColor kDartCarbon(0.14f, 0.17f, 0.22f, 1.0f);
    const FLinearColor kDartTealTrim(0.16f, 0.78f, 0.74f, 1.0f);
    const FLinearColor kCanopyGlass(0.08f, 0.22f, 0.28f, 0.24f);
    const FLinearColor kAmberRadiator(0.98f, 0.58f, 0.14f, 1.0f);
    const FLinearColor kCyanWhitePlume(0.54f, 0.96f, 1.0f, 1.0f);
    const FLinearColor kPortNavRed(1.0f, 0.14f, 0.10f, 1.0f);
    const FLinearColor kStbdNavGreen(0.14f, 0.98f, 0.42f, 1.0f);

    const FRotator AlongX(90.0f, 0.0f, 0.0f);

    // 1. Sleek needle-nosed fuselage spine + chin intake + laser rangefinder spear.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_CoreBody"), FVector(-285.0, -68.0, -40.0), FVector(235.0, 68.0, 46.0), FRotator::ZeroRotator, EHullPartMat::Hull, kDartTitanium, 0.36f, 0.44f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_NoseFairing"), FVector(215.0, -48.0, -32.0), FVector(465.0, 48.0, 22.0), FRotator(-6.0f, 0.0f, 0.0f), EHullPartMat::Hull, kDartTitanium, 0.38f, 0.42f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_NeedleProw"), FVector(442.0, -24.0, -22.0), FVector(575.0, 24.0, 6.0), FRotator(-8.0f, 0.0f, 0.0f), EHullPartMat::Hull, kDartCarbon, 0.48f, 0.40f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_VentralKeel"), FVector(-220.0, -44.0, -62.0), FVector(210.0, 44.0, -36.0), FRotator::ZeroRotator, EHullPartMat::Deck, kDartCarbon, 0.64f, 0.42f);
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_PitotSpear"), FVector(610.0, 0.0, -10.0), 5.5f, 82.0f, AlongX, EHullPartMat::Deck, kDartCarbon, 0.72f, 0.34f);
    AddHullSphere(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_SensorTip"), FVector(652.0, 0.0, -10.0), FVector(7.0, 7.0, 7.0), EHullPartMat::Emissive, kDartTealTrim, 0.1f, 0.2f, 2.8f);

    // 2. Compact faceted interceptor canopy frame + translucent tinted glass.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_CanopyFrameRear"), FVector(42.0, -46.0, 42.0), FVector(88.0, 46.0, 82.0), FRotator(14.0f, 0.0f, 0.0f), EHullPartMat::Hull, kDartCarbon, 0.46f, 0.42f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_CanopySpine"), FVector(80.0, -7.0, 32.0), FVector(255.0, 7.0, 78.0), FRotator(-18.0f, 0.0f, 0.0f), EHullPartMat::Hull, kDartCarbon, 0.46f, 0.42f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_CanopyGlass"), FVector(78.0, -42.0, 30.0), FVector(252.0, 42.0, 76.0), FRotator(-18.0f, 0.0f, 0.0f), EHullPartMat::Glass, kCanopyGlass);

    // 3. Swept forward-cant interceptor wings + phosphor-teal leading accents + dorsal V-stabilizers.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_ForwardWingPort"), FVector(-155.0, -335.0, -18.0), FVector(155.0, -64.0, 8.0), FRotator(0.0f, 24.0f, -6.0f), EHullPartMat::Hull, kDartCarbon, 0.44f, 0.42f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_ForwardWingStbd"), FVector(-155.0, 64.0, -18.0), FVector(155.0, 335.0, 8.0), FRotator(0.0f, -24.0f, 6.0f), EHullPartMat::Hull, kDartCarbon, 0.44f, 0.42f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_WingTrimPort"), FVector(10.0, -310.0, -8.0), FVector(65.0, -80.0, 11.0), FRotator(0.0f, 24.0f, -6.0f), EHullPartMat::Emissive, kDartTealTrim, 0.1f, 0.2f, 1.4f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_WingTrimStbd"), FVector(10.0, 80.0, -8.0), FVector(65.0, 310.0, 11.0), FRotator(0.0f, -24.0f, 6.0f), EHullPartMat::Emissive, kDartTealTrim, 0.1f, 0.2f, 1.4f);

    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_TailFinPort"), FVector(-305.0, -124.0, 30.0), FVector(-130.0, -52.0, 108.0), FRotator(0.0f, 0.0f, -28.0f), EHullPartMat::Hull, kDartTitanium, 0.38f, 0.44f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_TailFinStbd"), FVector(-305.0, 52.0, 30.0), FVector(-130.0, 124.0, 108.0), FRotator(0.0f, 0.0f, 28.0f), EHullPartMat::Hull, kDartTitanium, 0.38f, 0.44f);

    // Compact dorsal radiator strips (tracked in RadiatorFinMIDs for live thermal glow).
    auto AddDartRadiator = [&](const FString& Name, const FVector& MinCm, const FVector& MaxCm)
    {
        UMaterialInstanceDynamic* FinMID = nullptr;
        UStaticMeshComponent* FinComp = AddHullBox(
            Owner, AssemblyRoot, Assets, OutRefs, Name, MinCm, MaxCm, FRotator::ZeroRotator,
            EHullPartMat::Emissive, kAmberRadiator, 0.2f, 0.3f, 1.4f, &FinMID);
        if (FinComp) OutRefs.RadiatorFinMeshes.Add(FinComp);
        if (FinMID) OutRefs.RadiatorFinMIDs.Add(FinMID);
    };
    AddDartRadiator(TEXT("Dart_RadStripPort"), FVector(-245.0, -54.0, 46.0), FVector(-55.0, -40.0, 56.0));
    AddDartRadiator(TEXT("Dart_RadStripStbd"), FVector(-245.0, 40.0, 46.0), FVector(-55.0, 54.0, 56.0));

    // Wingtip red/green nav strobes.
    AddHullSphere(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_NavStrobePort"), FVector(95.0, -342.0, -14.0), FVector(10.0, 10.0, 10.0), EHullPartMat::Emissive, kPortNavRed, 0.1f, 0.2f, 3.6f);
    AddHullSphere(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_NavStrobeStbd"), FVector(95.0, 342.0, -14.0), FVector(10.0, 10.0, 10.0), EHullPartMat::Emissive, kStbdNavGreen, 0.1f, 0.2f, 3.6f);
    OutRefs.PortNavLight = AddHullPointLight(Owner, AssemblyRoot, TEXT("Dart_PortNavLight"), FVector(95.0, -356.0, -14.0), kPortNavRed, 1400.0f, 380.0f);
    OutRefs.StarboardNavLight = AddHullPointLight(Owner, AssemblyRoot, TEXT("Dart_StbdNavLight"), FVector(95.0, 356.0, -14.0), kStbdNavGreen, 1400.0f, 380.0f);

    // 4. Single high-intensity centerline engine bell + cyan-white thruster plume.
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_EngineCowling"), FVector(-288.0, 0.0, 0.0), 54.0f, 96.0f, AlongX, EHullPartMat::Hull, kDartCarbon, 0.60f, 0.38f);
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Dart_NozzleRing"), FVector(-340.0, 0.0, 0.0), 48.0f, 30.0f, AlongX, EHullPartMat::Deck, kDartCarbon, 0.76f, 0.32f);

    // Pitch=+90 deg maps Cone apex (+Z) aft along -X with wide base (-Z) flush inside the nozzle.
    const FRotator PlumeAftRot(90.0f, 0.0f, 0.0f);
    OutRefs.BasePlumeScale = FVector(0.96, 0.96, 2.85);
    OutRefs.BaseLeftPlumeNozzleCm = FVector(-348.0, 0.0, 0.0);

    UMaterialInstanceDynamic* MainPlumeMID = MakePartMID(Owner, Assets, EHullPartMat::Emissive, kCyanWhitePlume, 0.1f, 0.2f, 4.2f);
    OutRefs.LeftPlumeMID = MainPlumeMID;
    const FVector InitPlumePos = OutRefs.BaseLeftPlumeNozzleCm - FVector(OutRefs.BasePlumeScale.Z * 50.0, 0.0, 0.0);
    OutRefs.LeftPlumeMesh = SpawnHullMeshPart(Owner, AssemblyRoot, Assets.Cone, TEXT("Dart_CenterPlume"), InitPlumePos, PlumeAftRot, OutRefs.BasePlumeScale, MainPlumeMID, false);
    if (OutRefs.LeftPlumeMesh)
    {
        OutRefs.EmissiveMeshes.Add(OutRefs.LeftPlumeMesh);
        ++OutRefs.TotalMeshCount;
    }

    OutRefs.ThrusterLight = AddHullPointLight(Owner, AssemblyRoot, TEXT("Dart_ThrusterLight"), FVector(-410.0, 0.0, 0.0), kCyanWhitePlume, 6200.0f, 1800.0f);

    UpdateKestrel7Thrusters(OutRefs, 0.35f, 1.0f, false);

    UE_LOG(LogSpacewar, Log, TEXT("USpacewarHullAssembler built Class-II Dart Interceptor exterior (%d meshes, authoredPbr=%s)"),
        OutRefs.TotalMeshCount,
        OutRefs.bUsingAuthoredPbrMaterials ? TEXT("yes") : TEXT("fallback"));

    return true;
}

bool USpacewarHullAssembler::BuildBulwarkSalvagerExterior(AActor* Owner, USceneComponent* Root, FSpacewarHullVisualRefs& OutRefs)
{
    if (!Owner || !Root || Owner->HasAnyFlags(RF_ClassDefaultObject))
    {
        return false;
    }

    ClearHullAssembly(OutRefs);

    const FHullAssetBundle Assets = LoadHullAssets();
    if (!Assets.Cube || !Assets.Cylinder || !Assets.Cone || !Assets.Sphere)
    {
        UE_LOG(LogSpacewar, Warning, TEXT("USpacewarHullAssembler: Engine BasicShapes unavailable for Class-VI Bulwark Salvager."));
        return false;
    }

    USceneComponent* AssemblyRoot = NewObject<USceneComponent>(
        Owner,
        MakeUniqueObjectName(Owner, USceneComponent::StaticClass(), TEXT("BulwarkSalvager_HullAssemblyRoot")));
    if (!AssemblyRoot)
    {
        return false;
    }

    AssemblyRoot->SetupAttachment(Root);
    AssemblyRoot->SetUsingAbsoluteScale(true);
    AssemblyRoot->SetRelativeLocation(FVector::ZeroVector);
    AssemblyRoot->SetRelativeRotation(FRotator::ZeroRotator);
    AssemblyRoot->SetRelativeScale3D(FVector::OneVector);
    if (Owner->GetWorld())
    {
        AssemblyRoot->RegisterComponent();
    }

    OutRefs.HullAssemblyRoot = AssemblyRoot;
    OutRefs.bUsingAuthoredPbrMaterials = Assets.bAuthoredHull && Assets.bAuthoredDeck && Assets.bAuthoredEmissive;
    OutRefs.bUsingAuthoredGlass = Assets.bAuthoredGlass;

    const FLinearColor kHeavyCeramic(0.36f, 0.38f, 0.40f, 1.0f);
    const FLinearColor kIndustrialSlate(0.16f, 0.19f, 0.23f, 1.0f);
    const FLinearColor kHeavyDeckSteel(0.11f, 0.13f, 0.15f, 1.0f);
    const FLinearColor kCargoAmber(0.90f, 0.56f, 0.12f, 1.0f);
    const FLinearColor kCargoPodTan(0.44f, 0.41f, 0.35f, 1.0f);
    const FLinearColor kSalvageTeal(0.22f, 0.92f, 0.86f, 1.0f);
    const FLinearColor kBridgeGlass(0.08f, 0.20f, 0.26f, 0.26f);
    const FLinearColor kQuadPlumeCyan(0.28f, 0.86f, 1.0f, 1.0f);
    const FLinearColor kPortNavRed(1.0f, 0.14f, 0.10f, 1.0f);
    const FLinearColor kStbdNavGreen(0.14f, 0.98f, 0.42f, 1.0f);

    const FRotator AlongX(90.0f, 0.0f, 0.0f);

    // 1. Wide industrial twin-pontoon hull + heavy reinforced bow rams + cross-bridge hull.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_PontoonPort"), FVector(-515.0, -420.0, -108.0), FVector(455.0, -210.0, 94.0), FRotator::ZeroRotator, EHullPartMat::Hull, kHeavyCeramic, 0.34f, 0.54f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_PontoonStbd"), FVector(-515.0, 210.0, -108.0), FVector(455.0, 420.0, 94.0), FRotator::ZeroRotator, EHullPartMat::Hull, kHeavyCeramic, 0.34f, 0.54f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_PontoonKeelPort"), FVector(-495.0, -398.0, -138.0), FVector(430.0, -230.0, -104.0), FRotator::ZeroRotator, EHullPartMat::Deck, kHeavyDeckSteel, 0.66f, 0.44f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_PontoonKeelStbd"), FVector(-495.0, 230.0, -138.0), FVector(430.0, 398.0, -104.0), FRotator::ZeroRotator, EHullPartMat::Deck, kHeavyDeckSteel, 0.66f, 0.44f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_BowBumperPort"), FVector(445.0, -412.0, -88.0), FVector(535.0, -225.0, 62.0), FRotator(-10.0f, 0.0f, 0.0f), EHullPartMat::Hull, kCargoAmber, 0.30f, 0.56f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_BowBumperStbd"), FVector(445.0, 225.0, -88.0), FVector(535.0, 412.0, 62.0), FRotator(-10.0f, 0.0f, 0.0f), EHullPartMat::Hull, kCargoAmber, 0.30f, 0.56f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_CrossHullCore"), FVector(-435.0, -224.0, -76.0), FVector(235.0, 224.0, 108.0), FRotator::ZeroRotator, EHullPartMat::Hull, kIndustrialSlate, 0.42f, 0.48f, 1.0f, nullptr, true);

    // 2. Armored raised command bridge tower + panoramic bridge glass + comms mast.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_BridgeTower"), FVector(85.0, -134.0, 104.0), FVector(310.0, 134.0, 192.0), FRotator::ZeroRotator, EHullPartMat::Hull, kIndustrialSlate, 0.40f, 0.48f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_BridgeGlass"), FVector(286.0, -112.0, 126.0), FVector(318.0, 112.0, 174.0), FRotator(-12.0f, 0.0f, 0.0f), EHullPartMat::Glass, kBridgeGlass);
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_CommsMast"), FVector(165.0, 88.0, 244.0), 8.0f, 112.0f, FRotator::ZeroRotator, EHullPartMat::Deck, kHeavyDeckSteel, 0.70f, 0.38f);

    // 3. Dorsal amber cargo frames, modular freight pods, and dorsal radiator banks.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_CargoFramePortFore"), FVector(40.0, -395.0, 94.0), FVector(295.0, -235.0, 154.0), FRotator::ZeroRotator, EHullPartMat::Hull, kCargoAmber, 0.28f, 0.56f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_CargoFrameStbdFore"), FVector(40.0, 235.0, 94.0), FVector(295.0, 395.0, 154.0), FRotator::ZeroRotator, EHullPartMat::Hull, kCargoAmber, 0.28f, 0.56f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_CargoPodPortAft"), FVector(-395.0, -385.0, 94.0), FVector(-45.0, -245.0, 168.0), FRotator::ZeroRotator, EHullPartMat::Hull, kCargoPodTan, 0.25f, 0.58f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_CargoPodStbdAft"), FVector(-395.0, 245.0, 94.0), FVector(-45.0, 385.0, 168.0), FRotator::ZeroRotator, EHullPartMat::Hull, kCargoPodTan, 0.25f, 0.58f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_CargoRailPort"), FVector(-410.0, -398.0, 168.0), FVector(310.0, -384.0, 184.0), FRotator::ZeroRotator, EHullPartMat::Hull, kCargoAmber, 0.28f, 0.54f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_CargoRailStbd"), FVector(-410.0, 384.0, 168.0), FVector(310.0, 398.0, 184.0), FRotator::ZeroRotator, EHullPartMat::Hull, kCargoAmber, 0.28f, 0.54f);

    auto AddBulwarkRadiator = [&](const FString& Name, const FVector& MinCm, const FVector& MaxCm, const FRotator& Rot)
    {
        UMaterialInstanceDynamic* FinMID = nullptr;
        UStaticMeshComponent* FinComp = AddHullBox(
            Owner, AssemblyRoot, Assets, OutRefs, Name, MinCm, MaxCm, Rot,
            EHullPartMat::Emissive, kCargoAmber, 0.2f, 0.3f, 1.5f, &FinMID);
        if (FinComp) OutRefs.RadiatorFinMeshes.Add(FinComp);
        if (FinMID) OutRefs.RadiatorFinMIDs.Add(FinMID);
    };
    AddBulwarkRadiator(TEXT("Blk_RadFinPort"), FVector(-385.0, -148.0, 110.0), FVector(-65.0, -134.0, 196.0), FRotator(0.0f, 0.0f, -24.0f));
    AddBulwarkRadiator(TEXT("Blk_RadFinStbd"), FVector(-385.0, 134.0, 110.0), FVector(-65.0, 148.0, 196.0), FRotator(0.0f, 0.0f, 24.0f));

    // 4. Dual bow salvage bays + magnetic grapple arms + phosphor-teal floodlight strips.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_SalvageBayPortDeck"), FVector(230.0, -210.0, -92.0), FVector(430.0, -28.0, -68.0), FRotator::ZeroRotator, EHullPartMat::Deck, kHeavyDeckSteel, 0.68f, 0.42f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_SalvageBayStbdDeck"), FVector(230.0, 28.0, -92.0), FVector(430.0, 210.0, -68.0), FRotator::ZeroRotator, EHullPartMat::Deck, kHeavyDeckSteel, 0.68f, 0.42f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_SalvageArmPort"), FVector(340.0, -198.0, -64.0), FVector(495.0, -172.0, -34.0), FRotator(0.0f, 12.0f, 0.0f), EHullPartMat::Hull, kCargoAmber, 0.36f, 0.50f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_SalvageArmStbd"), FVector(340.0, 172.0, -64.0), FVector(495.0, 198.0, -34.0), FRotator(0.0f, -12.0f, 0.0f), EHullPartMat::Hull, kCargoAmber, 0.36f, 0.50f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_SalvageBeaconPort"), FVector(240.0, -206.0, -22.0), FVector(415.0, -194.0, -10.0), FRotator::ZeroRotator, EHullPartMat::Emissive, kSalvageTeal, 0.1f, 0.2f, 2.2f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_SalvageBeaconStbd"), FVector(240.0, 194.0, -22.0), FVector(415.0, 206.0, -10.0), FRotator::ZeroRotator, EHullPartMat::Emissive, kSalvageTeal, 0.1f, 0.2f, 2.2f);

    // 5. Outer pontoon nav strobes.
    AddHullSphere(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_NavStrobePort"), FVector(120.0, -432.0, 12.0), FVector(14.0, 14.0, 14.0), EHullPartMat::Emissive, kPortNavRed, 0.1f, 0.2f, 3.4f);
    AddHullSphere(Owner, AssemblyRoot, Assets, OutRefs, TEXT("Blk_NavStrobeStbd"), FVector(120.0, 432.0, 12.0), FVector(14.0, 14.0, 14.0), EHullPartMat::Emissive, kStbdNavGreen, 0.1f, 0.2f, 3.4f);
    OutRefs.PortNavLight = AddHullPointLight(Owner, AssemblyRoot, TEXT("Blk_PortNavLight"), FVector(120.0, -450.0, 14.0), kPortNavRed, 1800.0f, 480.0f);
    OutRefs.StarboardNavLight = AddHullPointLight(Owner, AssemblyRoot, TEXT("Blk_StbdNavLight"), FVector(120.0, 450.0, 14.0), kStbdNavGreen, 1800.0f, 480.0f);

    // 6. Quad heavy engine bells + quad glowing plumes (2 main + 2 upper).
    const FVector QuadNozzles[4] = {
        FVector(-548.0, -315.0, -46.0),
        FVector(-548.0,  315.0, -46.0),
        FVector(-548.0, -315.0,  46.0),
        FVector(-548.0,  315.0,  46.0)
    };
    for (int32 q = 0; q < 4; ++q)
    {
        AddHullCylinder(
            Owner, AssemblyRoot, Assets, OutRefs,
            FString::Printf(TEXT("Blk_QuadNozzle_%d"), q),
            QuadNozzles[q] + FVector(22.0, 0.0, 0.0),
            44.0f, 56.0f, AlongX, EHullPartMat::Deck, kHeavyDeckSteel, 0.72f, 0.36f);
    }

    const FRotator PlumeAftRot(90.0f, 0.0f, 0.0f);
    OutRefs.BasePlumeScale = FVector(0.80, 0.80, 2.05);
    OutRefs.BaseLeftPlumeNozzleCm = QuadNozzles[0];
    OutRefs.BaseRightPlumeNozzleCm = QuadNozzles[1];

    auto SpawnQuadPlume = [&](int32 Idx, const FVector& NozzleCm, TObjectPtr<UStaticMeshComponent>* OutMeshSlot, TObjectPtr<UMaterialInstanceDynamic>* OutMidSlot, bool bAddToExtra)
    {
        UMaterialInstanceDynamic* PlumeMID = MakePartMID(Owner, Assets, EHullPartMat::Emissive, kQuadPlumeCyan, 0.1f, 0.2f, 3.0f);
        const FVector InitPos = NozzleCm - FVector(OutRefs.BasePlumeScale.Z * 50.0, 0.0, 0.0);
        UStaticMeshComponent* PlumeMesh = SpawnHullMeshPart(
            Owner, AssemblyRoot, Assets.Cone,
            FString::Printf(TEXT("Blk_QuadPlume_%d"), Idx),
            InitPos, PlumeAftRot, OutRefs.BasePlumeScale, PlumeMID, false);
        if (OutMeshSlot) *OutMeshSlot = PlumeMesh;
        if (OutMidSlot) *OutMidSlot = PlumeMID;
        if (PlumeMesh)
        {
            OutRefs.EmissiveMeshes.Add(PlumeMesh);
            ++OutRefs.TotalMeshCount;
        }
        if (bAddToExtra)
        {
            OutRefs.ExtraPlumeMeshes.Add(PlumeMesh);
            OutRefs.ExtraPlumeMIDs.Add(PlumeMID);
            OutRefs.ExtraPlumeNozzlesCm.Add(NozzleCm);
        }
    };

    SpawnQuadPlume(0, QuadNozzles[0], &OutRefs.LeftPlumeMesh, &OutRefs.LeftPlumeMID, false);
    SpawnQuadPlume(1, QuadNozzles[1], &OutRefs.RightPlumeMesh, &OutRefs.RightPlumeMID, false);
    SpawnQuadPlume(2, QuadNozzles[2], nullptr, nullptr, true);
    SpawnQuadPlume(3, QuadNozzles[3], nullptr, nullptr, true);

    OutRefs.ThrusterLight = AddHullPointLight(Owner, AssemblyRoot, TEXT("Blk_QuadThrusterLight"), FVector(-610.0, 0.0, 0.0), kQuadPlumeCyan, 7800.0f, 2400.0f);

    UpdateKestrel7Thrusters(OutRefs, 0.25f, 1.0f, false);

    UE_LOG(LogSpacewar, Log, TEXT("USpacewarHullAssembler built Class-VI Bulwark Salvager exterior (%d meshes, 4 plumes, authoredPbr=%s)"),
        OutRefs.TotalMeshCount,
        OutRefs.bUsingAuthoredPbrMaterials ? TEXT("yes") : TEXT("fallback"));

    return true;
}

void USpacewarHullAssembler::UpdateKestrel7Thrusters(
    const FSpacewarHullVisualRefs& Refs,
    float ForwardThrottle,
    float DriveEfficiency,
    bool bOverheating)
{
    const float Eff = FMath::Clamp(DriveEfficiency, 0.0f, 1.0f);
    const float AbsThrottle = FMath::Clamp(FMath::Abs(ForwardThrottle), 0.0f, 1.0f);
    const bool bEngineOnline = Eff > 0.04f;
    const float ThrustLevel = bEngineOnline ? FMath::Clamp(0.24f + 0.76f * AbsThrottle * Eff, 0.0f, 1.0f) : 0.0f;

    const double LengthScale = Refs.BasePlumeScale.Z * static_cast<double>(FMath::Lerp(0.32f, 2.15f, ThrustLevel));
    const double RadiusScale = Refs.BasePlumeScale.X * static_cast<double>(FMath::Lerp(0.68f, 1.22f, ThrustLevel));
    const FVector PlumeScale(RadiusScale, RadiusScale, FMath::Max(0.05, LengthScale));
    const double HalfLenCm = PlumeScale.Z * 50.0;

    if (Refs.LeftPlumeMesh)
    {
        Refs.LeftPlumeMesh->SetVisibility(bEngineOnline);
        Refs.LeftPlumeMesh->SetRelativeScale3D(PlumeScale);
        Refs.LeftPlumeMesh->SetRelativeLocation(Refs.BaseLeftPlumeNozzleCm - FVector(HalfLenCm, 0.0, 0.0));
    }
    if (Refs.RightPlumeMesh)
    {
        Refs.RightPlumeMesh->SetVisibility(bEngineOnline);
        Refs.RightPlumeMesh->SetRelativeScale3D(PlumeScale);
        Refs.RightPlumeMesh->SetRelativeLocation(Refs.BaseRightPlumeNozzleCm - FVector(HalfLenCm, 0.0, 0.0));
    }
    for (int32 i = 0; i < Refs.ExtraPlumeMeshes.Num(); ++i)
    {
        UStaticMeshComponent* ExtraMesh = Refs.ExtraPlumeMeshes[i];
        if (!ExtraMesh) continue;
        ExtraMesh->SetVisibility(bEngineOnline);
        ExtraMesh->SetRelativeScale3D(PlumeScale);
        if (Refs.ExtraPlumeNozzlesCm.IsValidIndex(i))
        {
            ExtraMesh->SetRelativeLocation(Refs.ExtraPlumeNozzlesCm[i] - FVector(HalfLenCm, 0.0, 0.0));
        }
    }

    const FLinearColor PlumeTint = FMath::Lerp(
        FLinearColor(0.18f, 0.74f, 0.96f, 1.0f),
        FLinearColor(0.64f, 0.97f, 1.0f, 1.0f),
        ThrustLevel);
    const float PlumeGlow = bEngineOnline ? FMath::Lerp(1.3f, 5.8f, ThrustLevel) : 0.0f;

    auto ApplyPlumeMID = [&](UMaterialInstanceDynamic* MID)
    {
        if (!MID) return;
        const FLinearColor Effective = Refs.bUsingAuthoredPbrMaterials
            ? PlumeTint
            : FLinearColor(PlumeTint.R * PlumeGlow, PlumeTint.G * PlumeGlow, PlumeTint.B * PlumeGlow, 1.0f);
        MID->SetVectorParameterValue(TEXT("Color"), Effective);
        MID->SetScalarParameterValue(TEXT("EmissiveIntensity"), PlumeGlow);
        MID->SetScalarParameterValue(TEXT("PulseSpeed"), ThrustLevel > 0.7f ? 5.5f : 1.5f);
    };
    ApplyPlumeMID(Refs.LeftPlumeMID);
    ApplyPlumeMID(Refs.RightPlumeMID);
    for (UMaterialInstanceDynamic* ExtraMID : Refs.ExtraPlumeMIDs)
    {
        ApplyPlumeMID(ExtraMID);
    }

    if (Refs.ThrusterLight)
    {
        Refs.ThrusterLight->SetLightColor(PlumeTint);
        Refs.ThrusterLight->SetIntensity(bEngineOnline ? FMath::Lerp(1800.0f, 14500.0f, ThrustLevel) : 0.0f);
    }

    // Shift dorsal radiator fins to incandescent glowing amber-orange when overheating or under heavy burn.
    const FLinearColor RadiatorColor = bOverheating
        ? FLinearColor(1.0f, 0.24f, 0.06f, 1.0f)
        : FMath::Lerp(FLinearColor(0.92f, 0.52f, 0.12f, 1.0f), FLinearColor(1.0f, 0.68f, 0.18f, 1.0f), ThrustLevel);
    const float RadiatorGlow = bOverheating ? 4.8f : FMath::Lerp(1.35f, 2.75f, ThrustLevel);

    for (UMaterialInstanceDynamic* FinMID : Refs.RadiatorFinMIDs)
    {
        if (!FinMID) continue;
        const FLinearColor Effective = Refs.bUsingAuthoredPbrMaterials
            ? RadiatorColor
            : FLinearColor(RadiatorColor.R * RadiatorGlow, RadiatorColor.G * RadiatorGlow, RadiatorColor.B * RadiatorGlow, 1.0f);
        FinMID->SetVectorParameterValue(TEXT("Color"), Effective);
        FinMID->SetScalarParameterValue(TEXT("EmissiveIntensity"), RadiatorGlow);
        FinMID->SetScalarParameterValue(TEXT("PulseSpeed"), bOverheating ? 2.0f : 0.0f);
    }
}

bool USpacewarHullAssembler::BuildVesperaRaiderExterior(AActor* Owner, USceneComponent* Root, FSpacewarHullVisualRefs& OutRefs)
{
    if (!Owner || !Root || Owner->HasAnyFlags(RF_ClassDefaultObject))
    {
        return false;
    }

    ClearHullAssembly(OutRefs);

    const FHullAssetBundle Assets = LoadHullAssets();
    if (!Assets.Cube || !Assets.Cylinder || !Assets.Cone || !Assets.Sphere)
    {
        UE_LOG(LogSpacewar, Warning, TEXT("USpacewarHullAssembler: Engine BasicShapes unavailable for Vespera Raider-4."));
        return false;
    }

    USceneComponent* AssemblyRoot = NewObject<USceneComponent>(
        Owner,
        MakeUniqueObjectName(Owner, USceneComponent::StaticClass(), TEXT("VesperaRaider_HullAssemblyRoot")));
    if (!AssemblyRoot)
    {
        return false;
    }

    AssemblyRoot->SetupAttachment(Root);
    AssemblyRoot->SetUsingAbsoluteScale(true);
    AssemblyRoot->SetRelativeLocation(FVector::ZeroVector);
    AssemblyRoot->SetRelativeRotation(FRotator::ZeroRotator);
    AssemblyRoot->SetRelativeScale3D(FVector::OneVector);
    if (Owner->GetWorld())
    {
        AssemblyRoot->RegisterComponent();
    }

    OutRefs.HullAssemblyRoot = AssemblyRoot;
    OutRefs.bUsingAuthoredPbrMaterials = Assets.bAuthoredHull && Assets.bAuthoredDeck && Assets.bAuthoredEmissive;
    OutRefs.bUsingAuthoredGlass = Assets.bAuthoredGlass;
    OutRefs.bShieldUsesFallbackMaterial = Assets.bFallbackShield;

    // Vespera Raider hostile interceptor palette (crimson-slate + glowing red-orange ion)
    const FLinearColor kRaiderDarkSlate(0.14f, 0.14f, 0.17f, 1.0f);
    const FLinearColor kRaiderCrimson(0.68f, 0.12f, 0.10f, 1.0f);
    const FLinearColor kRaiderGunmetal(0.22f, 0.22f, 0.25f, 1.0f);
    const FLinearColor kIonPlume(1.0f, 0.28f, 0.08f, 1.0f);
    const FLinearColor kRailCoilOrange(1.0f, 0.44f, 0.10f, 1.0f);
    const FLinearColor kVisorGlow(1.0f, 0.18f, 0.12f, 1.0f);

    const FRotator AlongX(90.0f, 0.0f, 0.0f);

    // 1. Central armored core fuselage + predator visor canopy.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_CoreHull"), FVector(-310.0, -104.0, -56.0), FVector(245.0, 104.0, 68.0), FRotator::ZeroRotator, EHullPartMat::Hull, kRaiderDarkSlate, 0.42f, 0.44f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_NoseBeak"), FVector(230.0, -64.0, -44.0), FVector(370.0, 64.0, 26.0), FRotator(-14.0f, 0.0f, 0.0f), EHullPartMat::Hull, kRaiderCrimson, 0.36f, 0.46f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_CanopyHood"), FVector(78.0, -72.0, 56.0), FVector(245.0, 72.0, 96.0), FRotator(-16.0f, 0.0f, 0.0f), EHullPartMat::Hull, kRaiderDarkSlate, 0.45f, 0.42f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_CanopyVisor"), FVector(198.0, -58.0, 44.0), FVector(252.0, 58.0, 76.0), FRotator(-22.0f, 0.0f, 0.0f), EHullPartMat::Emissive, kVisorGlow, 0.1f, 0.2f, 2.8f);

    // 2. Twin forward-swept outrigger booms & forward-swept crimson-slate wings.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_BoomPort"), FVector(-250.0, -268.0, -38.0), FVector(455.0, -196.0, 34.0), FRotator::ZeroRotator, EHullPartMat::Hull, kRaiderDarkSlate, 0.44f, 0.42f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_BoomStbd"), FVector(-250.0, 196.0, -38.0), FVector(455.0, 268.0, 34.0), FRotator::ZeroRotator, EHullPartMat::Hull, kRaiderDarkSlate, 0.44f, 0.42f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_BoomBladePort"), FVector(425.0, -256.0, -24.0), FVector(535.0, -206.0, 22.0), FRotator(-10.0f, 6.0f, 0.0f), EHullPartMat::Hull, kRaiderCrimson, 0.36f, 0.46f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_BoomBladeStbd"), FVector(425.0, 206.0, -24.0), FVector(535.0, 256.0, 22.0), FRotator(-10.0f, -6.0f, 0.0f), EHullPartMat::Hull, kRaiderCrimson, 0.36f, 0.46f, 1.0f, nullptr, true);

    // Forward-swept wing bridges & outer serrated wings.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_InnerWingPort"), FVector(-120.0, -238.0, -20.0), FVector(165.0, -98.0, 18.0), FRotator(0.0f, 18.0f, -4.0f), EHullPartMat::Hull, kRaiderCrimson, 0.38f, 0.46f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_InnerWingStbd"), FVector(-120.0, 98.0, -20.0), FVector(165.0, 238.0, 18.0), FRotator(0.0f, -18.0f, 4.0f), EHullPartMat::Hull, kRaiderCrimson, 0.38f, 0.46f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_OuterWingPort"), FVector(-260.0, -468.0, -18.0), FVector(60.0, -252.0, 14.0), FRotator(0.0f, 26.0f, -8.0f), EHullPartMat::Hull, kRaiderDarkSlate, 0.44f, 0.42f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_OuterWingStbd"), FVector(-260.0, 252.0, -18.0), FVector(60.0, 468.0, 14.0), FRotator(0.0f, -26.0f, 8.0f), EHullPartMat::Hull, kRaiderDarkSlate, 0.44f, 0.42f, 1.0f, nullptr, true);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_VentralFinPort"), FVector(-310.0, -246.0, -110.0), FVector(-140.0, -226.0, -34.0), FRotator(0.0f, 0.0f, 16.0f), EHullPartMat::Hull, kRaiderCrimson, 0.36f, 0.46f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_VentralFinStbd"), FVector(-310.0, 226.0, -110.0), FVector(-140.0, 246.0, -34.0), FRotator(0.0f, 0.0f, -16.0f), EHullPartMat::Hull, kRaiderCrimson, 0.36f, 0.46f);

    // 3. Dorsal railgun spine with glowing accelerator channel.
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_RailgunHousing"), FVector(-180.0, -38.0, 68.0), FVector(120.0, 38.0, 114.0), FRotator::ZeroRotator, EHullPartMat::Deck, kRaiderGunmetal, 0.68f, 0.38f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_RailBarrelPort"), FVector(80.0, -26.0, 74.0), FVector(505.0, -12.0, 102.0), FRotator::ZeroRotator, EHullPartMat::Deck, kRaiderGunmetal, 0.72f, 0.34f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_RailBarrelStbd"), FVector(80.0, 12.0, 74.0), FVector(505.0, 26.0, 102.0), FRotator::ZeroRotator, EHullPartMat::Deck, kRaiderGunmetal, 0.72f, 0.34f);
    AddHullBox(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_RailCoilCore"), FVector(96.0, -10.0, 82.0), FVector(488.0, 10.0, 94.0), FRotator::ZeroRotator, EHullPartMat::Emissive, kRailCoilOrange, 0.1f, 0.2f, 3.2f);

    // 4. Twin aft ion engine pods + glowing red-orange ion plumes.
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_IonNacellePort"), FVector(-295.0, -232.0, -4.0), 48.0f, 165.0f, AlongX, EHullPartMat::Deck, kRaiderGunmetal, 0.70f, 0.38f);
    AddHullCylinder(Owner, AssemblyRoot, Assets, OutRefs, TEXT("VR_IonNacelleStbd"), FVector(-295.0, 232.0, -4.0), 48.0f, 165.0f, AlongX, EHullPartMat::Deck, kRaiderGunmetal, 0.70f, 0.38f);

    // Pitch=+90 deg maps Cone apex (+Z) aft along -X with wide base (-Z) flush inside the ion nacelle nozzle.
    const FRotator PlumeAftRot(90.0f, 0.0f, 0.0f);
    OutRefs.BasePlumeScale = FVector(0.76, 0.76, 2.35);
    OutRefs.BaseLeftPlumeNozzleCm = FVector(-372.0, -232.0, -4.0);
    OutRefs.BaseRightPlumeNozzleCm = FVector(-372.0, 232.0, -4.0);

    UMaterialInstanceDynamic* LeftPlumeMID = MakePartMID(Owner, Assets, EHullPartMat::Emissive, kIonPlume, 0.1f, 0.2f, 4.4f);
    UMaterialInstanceDynamic* RightPlumeMID = MakePartMID(Owner, Assets, EHullPartMat::Emissive, kIonPlume, 0.1f, 0.2f, 4.4f);
    OutRefs.LeftPlumeMID = LeftPlumeMID;
    OutRefs.RightPlumeMID = RightPlumeMID;

    const FVector InitLeftPos = OutRefs.BaseLeftPlumeNozzleCm - FVector(OutRefs.BasePlumeScale.Z * 50.0, 0.0, 0.0);
    const FVector InitRightPos = OutRefs.BaseRightPlumeNozzleCm - FVector(OutRefs.BasePlumeScale.Z * 50.0, 0.0, 0.0);
    OutRefs.LeftPlumeMesh = SpawnHullMeshPart(Owner, AssemblyRoot, Assets.Cone, TEXT("VR_IonPlumeLeft"), InitLeftPos, PlumeAftRot, OutRefs.BasePlumeScale, LeftPlumeMID, false);
    OutRefs.RightPlumeMesh = SpawnHullMeshPart(Owner, AssemblyRoot, Assets.Cone, TEXT("VR_IonPlumeRight"), InitRightPos, PlumeAftRot, OutRefs.BasePlumeScale, RightPlumeMID, false);
    if (OutRefs.LeftPlumeMesh)
    {
        OutRefs.EmissiveMeshes.Add(OutRefs.LeftPlumeMesh);
        ++OutRefs.TotalMeshCount;
    }
    if (OutRefs.RightPlumeMesh)
    {
        OutRefs.EmissiveMeshes.Add(OutRefs.RightPlumeMesh);
        ++OutRefs.TotalMeshCount;
    }

    OutRefs.ThrusterLight = AddHullPointLight(Owner, AssemblyRoot, TEXT("VR_IonThrusterLight"), FVector(-440.0, 0.0, -4.0), kIonPlume, 6400.0f, 1800.0f);

    // 5. Elliptical directional shield shell reference (driven by ASpacewarEnemyShipActor on hits).
    if (Assets.ShieldMat)
    {
        UMaterialInstanceDynamic* ShieldMID = UMaterialInstanceDynamic::Create(Assets.ShieldMat, Owner);
        OutRefs.ShieldShellMID = ShieldMID;
        OutRefs.ShieldShellMesh = SpawnHullMeshPart(
            Owner,
            AssemblyRoot,
            Assets.Sphere,
            TEXT("VR_ShieldShell"),
            FVector(40.0, 0.0, 0.0),
            FRotator::ZeroRotator,
            FVector(12.2, 10.8, 4.8),
            ShieldMID,
            false);
        if (OutRefs.ShieldShellMesh)
        {
            OutRefs.ShieldShellMesh->SetVisibility(false);
        }
    }

    UE_LOG(LogSpacewar, Log, TEXT("USpacewarHullAssembler built Vespera Raider-4 exterior (%d meshes, authoredPbr=%s)"),
        OutRefs.TotalMeshCount,
        OutRefs.bUsingAuthoredPbrMaterials ? TEXT("yes") : TEXT("fallback"));

    return true;
}

void USpacewarHullAssembler::UpdateVesperaRaiderVisuals(
    const FSpacewarHullVisualRefs& Refs,
    float DriveEfficiency,
    float HullIntegrity,
    bool bIncapacitated,
    bool bDestroyed,
    float ElapsedSeconds)
{
    const bool bEnginesActive = !bDestroyed && !bIncapacitated && (DriveEfficiency > 0.05f);
    const float PlumeScaleFactor = bEnginesActive ? FMath::Clamp(0.6f + 0.65f * DriveEfficiency, 0.4f, 1.3f) : 0.0f;

    if (Refs.LeftPlumeMesh)
    {
        Refs.LeftPlumeMesh->SetVisibility(bEnginesActive);
        if (bEnginesActive)
        {
            const FVector S(Refs.BasePlumeScale.X, Refs.BasePlumeScale.Y, Refs.BasePlumeScale.Z * PlumeScaleFactor);
            Refs.LeftPlumeMesh->SetRelativeScale3D(S);
            Refs.LeftPlumeMesh->SetRelativeLocation(Refs.BaseLeftPlumeNozzleCm - FVector(S.Z * 50.0, 0.0, 0.0));
        }
    }
    if (Refs.RightPlumeMesh)
    {
        Refs.RightPlumeMesh->SetVisibility(bEnginesActive);
        if (bEnginesActive)
        {
            const FVector S(Refs.BasePlumeScale.X, Refs.BasePlumeScale.Y, Refs.BasePlumeScale.Z * PlumeScaleFactor);
            Refs.RightPlumeMesh->SetRelativeScale3D(S);
            Refs.RightPlumeMesh->SetRelativeLocation(Refs.BaseRightPlumeNozzleCm - FVector(S.Z * 50.0, 0.0, 0.0));
        }
    }
    if (Refs.ThrusterLight)
    {
        Refs.ThrusterLight->SetIntensity(bEnginesActive ? (6400.0f * PlumeScaleFactor) : 0.0f);
    }

    // Darken or char armor plating cleanly on damage / incapacitation / destruction.
    if (bDestroyed || bIncapacitated || HullIntegrity < 0.99f)
    {
        const float Flicker = bIncapacitated ? (0.75f + 0.25f * FMath::Sin(ElapsedSeconds * 15.0f)) : 1.0f;
        for (int32 i = 0; i < Refs.HullArmorMIDs.Num(); ++i)
        {
            UMaterialInstanceDynamic* MID = Refs.HullArmorMIDs[i];
            if (!MID) continue;
            if (bDestroyed)
            {
                MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.05f, 0.06f, 1.0f));
            }
            else if (bIncapacitated)
            {
                MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.24f * Flicker, 0.09f * Flicker, 0.08f, 1.0f));
            }
        }
    }
}

void USpacewarHullAssembler::SetHullVisibility(const FSpacewarHullVisualRefs& Refs, bool bVisible)
{
    for (UStaticMeshComponent* Comp : Refs.StructuralMeshes)
    {
        if (IsValid(Comp)) Comp->SetVisibility(bVisible);
    }
    for (UStaticMeshComponent* Comp : Refs.EmissiveMeshes)
    {
        if (IsValid(Comp)) Comp->SetVisibility(bVisible);
    }
    for (UStaticMeshComponent* Comp : Refs.GlassMeshes)
    {
        if (IsValid(Comp)) Comp->SetVisibility(bVisible);
    }
    if (IsValid(Refs.ThrusterLight))
    {
        Refs.ThrusterLight->SetVisibility(bVisible);
    }
    if (IsValid(Refs.PortNavLight))
    {
        Refs.PortNavLight->SetVisibility(bVisible);
    }
    if (IsValid(Refs.StarboardNavLight))
    {
        Refs.StarboardNavLight->SetVisibility(bVisible);
    }
}
