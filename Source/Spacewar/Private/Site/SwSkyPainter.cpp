// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwSkyPainter.h"

#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Spacewar.h"
#include "SpacewarCore/DeterministicRng.h"

using namespace SpacewarCore;

namespace
{
struct FPalette { FLinearColor Inner; FLinearColor Outer; };
const FPalette Palettes[] = {
    {{0.28f, 0.60f, 0.69f}, {0.90f, 0.24f, 0.27f}}, {{0.95f, 0.85f, 0.55f}, {0.16f, 0.52f, 0.60f}},
    {{0.60f, 0.70f, 1.00f}, {0.62f, 0.22f, 0.72f}}, {{0.45f, 0.75f, 0.70f}, {0.95f, 0.50f, 0.16f}},
    {{0.90f, 0.75f, 0.80f}, {0.25f, 0.34f, 0.80f}}};

/** Small local generator, so adding a sky detail never disturbs planets or encounters. */
struct FSkyRandom
{
    uint64 State;
    double Next()
    {
        State += 0x9E3779B97F4A7C15ull;
        uint64 Z = State;
        Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
        Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
        return static_cast<double>((Z ^ (Z >> 31)) >> 11) * (1.0 / 9007199254740992.0);
    }
    double Range(double A, double B) { return A + (B - A) * Next(); }
    FLinearColor Direction()
    {
        const double Lon = Range(0.0, UE_DOUBLE_TWO_PI);
        const double Z = FMath::Clamp((Next() + Next() + Next() - 1.5) * 0.9, -0.9, 0.9);
        const double R = FMath::Sqrt(1.0 - Z * Z);
        return FLinearColor(R * FMath::Cos(Lon), R * FMath::Sin(Lon), Z);
    }
};

/** Everything that makes one world differ from the next. What Shape means depends on the kind, see PlanetPaint.hlsl. */
struct FWorldLook
{
    FLinearColor Deep, Shallow, Lush, Arid, Rock, Air;
    float Sea = 0.5f, Ice = 1.0f, Clouds = 0.5f;
    float City = 1.0f;
    float AirHeight = 0.0022f;  // scale height in planet radii
    float AirDensity = 88.0f;
    FLinearColor Shape{0.0f, 0.0f, 0.0f, 0.0f};
    FLinearColor Shine{0.42f, 0.62f, 1.0f};
    float Albedo = 1.0f;        // how much light it throws back, 1 = the home world
    float Seed = 5.0f;
};

FLinearColor Mixed(const FLinearColor& A, const FLinearColor& B, double T)
{
    const float K = static_cast<float>(T);
    return FLinearColor(A.R + (B.R - A.R) * K, A.G + (B.G - A.G) * K, A.B + (B.B - A.B) * K);
}

FWorldLook LookOf(WorldKind Kind, uint64 PlanetSeed)
{
    static const FWorldLook Looks[] = {
        {{0.006f, 0.022f, 0.055f}, {0.02f, 0.13f, 0.15f}, {0.045f, 0.075f, 0.022f}, {0.26f, 0.17f, 0.085f}, {0.12f, 0.10f, 0.085f}, {0.18f, 0.42f, 1.0f}, 0.488f, 1.0f, 0.47f},  // ocean world
        {{0.006f, 0.052f, 0.056f}, {0.03f, 0.21f, 0.17f}, {0.120f, 0.022f, 0.036f}, {0.30f, 0.15f, 0.10f}, {0.13f, 0.09f, 0.08f}, {0.34f, 0.42f, 0.80f}, 0.50f, 0.8f, 0.46f},   // red gardens
        {{0.085f, 0.050f, 0.034f}, {0.20f, 0.11f, 0.06f}, {0.15f, 0.075f, 0.042f}, {0.35f, 0.165f, 0.074f}, {0.17f, 0.09f, 0.06f}, {0.75f, 0.52f, 0.36f}, 0.42f, 0.5f, 0.22f},   // rust desert
        {{0.030f, 0.115f, 0.19f}, {0.15f, 0.30f, 0.40f}, {0.33f, 0.40f, 0.455f}, {0.51f, 0.55f, 0.59f}, {0.10f, 0.085f, 0.075f}, {0.30f, 0.52f, 1.0f}, 0.47f, 1.0f, 0.36f}};          // ice
    // Giants: dark belts, bright zones, the poles, the great storm, and the thin dark lanes.
    static const FWorldLook Giants[] = {
        {{0.30f, 0.135f, 0.058f}, {0.54f, 0.455f, 0.33f}, {0.30f, 0.30f, 0.31f}, {0.55f, 0.18f, 0.08f}, {0.16f, 0.17f, 0.22f}, {0.50f, 0.66f, 1.0f}},   // brown belts, cream zones
        {{0.40f, 0.255f, 0.115f}, {0.52f, 0.40f, 0.225f}, {0.40f, 0.39f, 0.33f}, {0.74f, 0.58f, 0.40f}, {0.34f, 0.25f, 0.16f}, {0.80f, 0.80f, 0.85f}},   // golden and hazy
        {{0.030f, 0.105f, 0.34f}, {0.11f, 0.30f, 0.62f}, {0.045f, 0.16f, 0.40f}, {0.014f, 0.045f, 0.17f}, {0.02f, 0.06f, 0.22f}, {0.22f, 0.46f, 1.0f}}, // deep blue
        {{0.25f, 0.44f, 0.48f}, {0.48f, 0.66f, 0.67f}, {0.36f, 0.55f, 0.60f}, {0.62f, 0.72f, 0.70f}, {0.17f, 0.33f, 0.40f}, {0.34f, 0.62f, 1.0f}}};   // pale sea green

    FSkyRandom Random{PlanetSeed};
    Random.Next(); // once chose the kind; kept, so the home world stays as it was
    const float Seed = static_cast<float>(Random.Range(1.0, 60.0));
    const float SeaShift = static_cast<float>(Random.Range(-0.02, 0.02));
    FSkyRandom Dice{PlanetSeed ^ 0x6A09E667F3BCC908ull}; // everything below came later and has its own numbers
    FWorldLook Look = Looks[FMath::Min(static_cast<int32>(Kind), 3)];
    auto Any = [&Dice](double A, double B) { return static_cast<float>(Dice.Range(A, B)); };
    switch (Kind)
    {
    case WorldKind::Ocean:
        if (PlanetSeed != MakeStarSystem(HomeSystemSeed()).worldSeed) // home is the one everything was tuned on
        {
            Look.Sea += Any(-0.035, 0.055);   // from wide continents to scattered islands
            Look.Clouds += Any(-0.07, 0.06);
            Look.Lush = Mixed(Look.Lush, {0.030f, 0.070f, 0.030f}, Dice.Next());
            Look.Arid = Mixed(Look.Arid, {0.30f, 0.15f, 0.075f}, Dice.Next());
            Look.Shallow = Mixed(Look.Shallow, {0.015f, 0.10f, 0.17f}, Dice.Next());
            Look.Ice = Any(0.75, 1.0);
            Look.City = Dice.Next() < 0.6 ? Any(0.6, 1.0) : 0.0f;
        }
        break;
    case WorldKind::RedGarden:
        Look.Sea += Any(-0.03, 0.03);
        Look.Clouds += Any(-0.08, 0.05);
        Look.Lush = Mixed(Look.Lush, {0.072f, 0.022f, 0.085f}, Dice.Next());  // wine red to violet
        Look.Arid = Mixed(Look.Arid, {0.27f, 0.17f, 0.15f}, Dice.Next());
        Look.Shallow = Mixed(Look.Shallow, {0.03f, 0.15f, 0.17f}, Dice.Next());
        Look.Air = Mixed(Look.Air, {0.42f, 0.44f, 0.70f}, Dice.Next());
        Look.AirDensity = Any(92.0, 118.0);
        Look.Ice = Any(0.45, 0.75);
        Look.City = Dice.Next() < 0.35 ? Any(0.4, 0.9) : 0.0f;
        Look.Shine = {0.62f, 0.62f, 0.86f};
        Look.Albedo = 0.9f;
        break;
    case WorldKind::Rust:
    {
        const double Dark = Dice.Next();
        Look.Arid = Mixed(Mixed(Look.Arid, {0.37f, 0.22f, 0.115f}, Dice.Next()), {0.28f, 0.105f, 0.050f}, Dark * 0.6);
        Look.Lush = Mixed(Look.Lush, {0.085f, 0.055f, 0.042f}, Dark);
        Look.Deep = Mixed(Look.Deep, {0.050f, 0.040f, 0.036f}, Dark);
        Look.Sea = Any(0.40, 0.47);
        Look.Ice = Any(0.25, 0.9);
        Look.Clouds = Any(0.14, 0.34);
        Look.AirHeight = 0.0015f;
        Look.AirDensity = Any(22.0, 42.0);
        Look.City = Dice.Next() < 0.3 ? Any(0.25, 0.6) : 0.0f;
        Look.Shape = FLinearColor(Any(0.5, 1.0), FMath::FloorToFloat(Any(2.0, 7.0)), Any(0.35, 1.0), Any(0.3, 1.0)); // canyons, volcanoes, craters, dust in the air
        Look.Shine = {1.0f, 0.64f, 0.40f};
        Look.Albedo = 0.75f;
        break;
    }
    case WorldKind::Ice:
    {
        const double Stained = Dice.Next() < 0.5 ? Dice.Range(0.0, 0.3) : Dice.Range(0.6, 1.0); // 0 snow plains and mountains, 1 a cracked shell with rusty salts in the cracks
        Look.Shape = FLinearColor(static_cast<float>(Stained), Any(0.4, 1.0), Any(0.0, 1.0), Any(0.0, 1.0));
        Look.Deep = Mixed(Look.Deep, {0.085f, 0.18f, 0.22f}, Dice.Next());
        Look.Sea = Any(0.43, 0.52);
        Look.Clouds = Any(0.20, 0.36);
        Look.AirHeight = 0.0018f;
        Look.AirDensity = Any(24.0, 60.0);
        Look.City = 0.0f;
        Look.Shine = {0.78f, 0.89f, 1.0f};
        Look.Albedo = 1.3f;
        break;
    }
    case WorldKind::GasGiant:
    {
        static const double Share[] = {0.38, 0.62, 0.84, 1.0};
        const double Pick = Dice.Next();
        int32 Family = 0;
        while (Family < 3 && Pick >= Share[Family]) { ++Family; }
        Look = Giants[Family];
        Look.Deep = Mixed(Look.Deep, Look.Shallow, Dice.Range(0.0, 0.25));
        Look.Lush = Mixed(Look.Lush, Look.Deep, Dice.Range(0.0, 0.5));
        const float Warm = Any(0.93, 1.07);
        for (FLinearColor* C : {&Look.Deep, &Look.Shallow, &Look.Lush}) { C->R *= Warm; C->B /= Warm; }
        // Bands from pole to pole, storms, how torn the belts are, and the size of the great storm (0: none).
        const double Bands[] = {13.0, 15.0, 7.0, 8.0};
        const double Torn[] = {1.0, 0.42, 0.55, 0.30};
        Look.Shape = FLinearColor(static_cast<float>(Bands[Family] * Dice.Range(0.75, 1.3)), FMath::FloorToFloat(Any(5.0, 13.0)),
            static_cast<float>(Torn[Family] * Dice.Range(0.75, 1.2)), Dice.Next() < 0.7 ? Any(0.09, 0.19) : 0.0f);
        Look.Sea = static_cast<float>(Family);
        Look.Ice = Family == 2 ? 1.0f : Family == 3 ? 0.35f : 0.12f; // bright high wisps of frozen methane
        Look.City = 0.0f;
        Look.AirHeight = 0.0016f;
        Look.AirDensity = Family == 1 ? 70.0f : Family == 0 ? Any(26.0, 42.0) : Any(50.0, 75.0);
        const float Top = FMath::Max3(Look.Shallow.R, Look.Shallow.G, Look.Shallow.B);
        Look.Shine = FLinearColor(Look.Shallow.R / Top, Look.Shallow.G / Top, Look.Shallow.B / Top);
        Look.Albedo = Family == 2 ? 0.8f : 1.15f;
        break;
    }
    case WorldKind::Moon:
    {
        const double Warm = Dice.Next();
        Look.Deep = Mixed({0.060f, 0.060f, 0.064f}, {0.075f, 0.062f, 0.052f}, Warm);    // dark plains of old lava
        Look.Shallow = Mixed({0.080f, 0.076f, 0.074f}, {0.095f, 0.080f, 0.066f}, Warm); // and a second kind of it
        Look.Lush = Mixed({0.19f, 0.187f, 0.185f}, {0.21f, 0.18f, 0.155f}, Warm);       // highlands
        Look.Arid = Mixed({0.27f, 0.265f, 0.26f}, {0.28f, 0.25f, 0.22f}, Warm);
        Look.Rock = {0.44f, 0.43f, 0.42f};                                              // freshly broken rock
        Look.Air = {0.0f, 0.0f, 0.0f};
        Look.AirHeight = 0.0002f;
        Look.AirDensity = 0.0f;
        Look.Sea = Any(0.0, 1.0);                                                       // how much of it the lava flooded
        Look.Ice = Dice.Next() < 0.3 ? Any(0.3, 0.8) : 0.0f;                            // old frost at the poles
        Look.Clouds = 0.0f;
        Look.City = 0.0f;
        Look.Shape = FLinearColor(FMath::FloorToFloat(Any(3.0, 9.0)), FMath::FloorToFloat(Any(3.0, 9.0)), Any(0.7, 1.0), 0.0f); // basins, young craters with rays, how rough
        Look.Shine = Mixed({1.0f, 0.97f, 0.94f}, {1.0f, 0.90f, 0.80f}, Warm);
        Look.Albedo = 0.4f;
        break;
    }
    }
    if (Kind != WorldKind::GasGiant && Kind != WorldKind::Moon && Kind != WorldKind::Rust && Kind != WorldKind::Ice) { Look.Sea += SeaShift; }
    Look.Seed = Seed;
    return Look;
}

/** Brightness of the galaxy depends on how far out the observer sits. */
double ByRadius(double R, const double (&Values)[5])
{
    static const double Radii[5] = {2.9, 4.75, 7.6, 9.5, 11.5};
    for (int32 i = 1; i < 5; ++i)
    {
        if (R <= Radii[i])
        {
            return FMath::Lerp(Values[i - 1], Values[i], FMath::Clamp((R - Radii[i - 1]) / (Radii[i] - Radii[i - 1]), 0.0, 1.0));
        }
    }
    return Values[4];
}
} // namespace

USwSkyPainter::USwSkyPainter()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.bTickEvenWhenPaused = true;
}

void USwSkyPainter::Begin(uint64 SystemSeed, UMaterialInstanceDynamic* SkyMaterial)
{
    UMaterialInterface* PaintMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/M_SkyPaint.M_SkyPaint"));
    if (!PaintMaterial || !SkyMaterial)
    {
        UE_LOG(LogSpacewar, Warning, TEXT("Seeded sky skipped: materials are missing. Run Tools/unreal/import_kestrel.py."));
        return;
    }
    UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(PaintMaterial, this);

    FSkyRandom Random{SystemSeed};
    const double Angle = Random.Range(0.0, UE_DOUBLE_TWO_PI);
    const double Radius = Random.Range(3.0, 11.0);
    const double Height = FMath::Clamp((Random.Next() + Random.Next() - 1.0) * 0.4, -0.5, 0.5);
    const FPalette& Palette = Palettes[static_cast<int32>(Random.Next() * UE_ARRAY_COUNT(Palettes)) % UE_ARRAY_COUNT(Palettes)];
    const float Seed = static_cast<float>(SystemSeed % 100000ull);
    static const double Peaks[5] = {5.8, 4.2, 1.53, 1.16, 1.04};
    static const double Hazes[5] = {0.6, 0.14, 0.07, 0.035, 0.005};

    Paint->SetScalarParameterValue(TEXT("Seed"), Seed);
    Paint->SetVectorParameterValue(TEXT("Obs"), FLinearColor(Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle), Height));
    Paint->SetScalarParameterValue(TEXT("Arms"), static_cast<float>(2 + static_cast<int32>(Random.Next() * 4.0)));
    Paint->SetScalarParameterValue(TEXT("Dust"), static_cast<float>(Random.Range(0.55, 1.5)));
    Paint->SetScalarParameterValue(TEXT("Peak"), static_cast<float>(ByRadius(Radius, Peaks)));
    Paint->SetScalarParameterValue(TEXT("Haze"), static_cast<float>(ByRadius(Radius, Hazes)));
    Paint->SetScalarParameterValue(TEXT("GasGain"), static_cast<float>(Random.Range(0.09, 0.19)));
    Paint->SetVectorParameterValue(TEXT("NebDir"), Random.Direction());
    Paint->SetScalarParameterValue(TEXT("NebRad"), static_cast<float>(Random.Range(0.25, 0.75)));
    Paint->SetVectorParameterValue(TEXT("Neb2Dir"), Random.Direction());
    Paint->SetScalarParameterValue(TEXT("Neb2Rad"), Random.Next() < 0.35 ? 0.0f : static_cast<float>(Random.Range(0.15, 0.4)));
    Paint->SetVectorParameterValue(TEXT("NebIn"), Palette.Inner);
    Paint->SetVectorParameterValue(TEXT("NebOut"), Palette.Outer);
    Paint->SetScalarParameterValue(TEXT("NebGain"), static_cast<float>(Random.Range(0.03, 0.07)));

    SkyMaterial->SetScalarParameterValue(TEXT("Seed"), static_cast<float>(SystemSeed % 997ull));
    SkyMaterial->SetTextureParameterValue(TEXT("Gas"), Enqueue(SkyMap, Paint));
}

UTextureRenderTarget2D* USwSkyPainter::Enqueue(int32 Map, UMaterialInstanceDynamic* Paint)
{
    while (Kept.Num() <= Map)
    {
        UTextureRenderTarget2D* Fresh = UKismetRenderingLibrary::CreateRenderTarget2D(this, 4096, 2048, RTF_RGBA16f);
        Fresh->AddressX = TA_Wrap;
        Kept.Add(Fresh);
    }
    UTextureRenderTarget2D* Target = Kept[Map];
    // A picture that was still waiting or half done for the last system is not wanted any more.
    const int32 Old = Targets.Find(Target);
    if (Old != INDEX_NONE)
    {
        Targets.RemoveAt(Old);
        Paints.RemoveAt(Old);
        NextTile = Old == 0 ? 0 : NextTile;
    }
    Targets.Add(Target);
    Paints.Add(Paint);
    SetComponentTickEnabled(true);
    return Target;
}

void USwSkyPainter::PaintPlanet(uint64 PlanetSeed, UMaterialInstanceDynamic* PlanetMaterial)
{
    // The seed chooses one of the four worlds with land, as it did before star systems had kinds of their own.
    FSkyRandom Random{PlanetSeed};
    PaintPlanet(static_cast<WorldKind>(FMath::Min(static_cast<int32>(Random.Next() * 4.0), 3)), PlanetSeed, PlanetMaterial);
}

void USwSkyPainter::PaintPlanet(WorldKind Kind, uint64 PlanetSeed, UMaterialInstanceDynamic* PlanetMaterial)
{
    static const TCHAR* const Names[] = {TEXT(""), TEXT("RedGarden"), TEXT("Rust"), TEXT("Ice"), TEXT("GasGiant"), TEXT("Moon")};
    const FString Name = FString(TEXT("M_PlanetPaint")) + Names[FMath::Clamp(static_cast<int32>(Kind), 0, 5)];
    UMaterialInterface* PaintMaterial = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Kestrel/Materials/%s.%s"), *Name, *Name));
    if (!PaintMaterial || !PlanetMaterial)
    {
        UE_LOG(LogSpacewar, Error, TEXT("The world cannot be painted without %s. Run Tools/unreal/import_kestrel.py."), *Name);
        return;
    }
    const FWorldLook Look = LookOf(Kind, PlanetSeed);
    const TCHAR* Slots[] = {TEXT("Surf"), TEXT("Aux")};
    for (int32 Pass = 0; Pass < 2; ++Pass)
    {
        UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(PaintMaterial, this);
        Paint->SetScalarParameterValue(TEXT("Pass"), static_cast<float>(Pass));
        Paint->SetScalarParameterValue(TEXT("Seed"), Look.Seed);
        Paint->SetScalarParameterValue(TEXT("Sea"), Look.Sea);
        Paint->SetScalarParameterValue(TEXT("Ice"), Look.Ice);
        Paint->SetScalarParameterValue(TEXT("Clouds"), Look.Clouds);
        Paint->SetScalarParameterValue(TEXT("City"), Look.City);
        Paint->SetVectorParameterValue(TEXT("Deep"), Look.Deep);
        Paint->SetVectorParameterValue(TEXT("Shallow"), Look.Shallow);
        Paint->SetVectorParameterValue(TEXT("Lush"), Look.Lush);
        Paint->SetVectorParameterValue(TEXT("Arid"), Look.Arid);
        Paint->SetVectorParameterValue(TEXT("Rock"), Look.Rock);
        Paint->SetVectorParameterValue(TEXT("Shape"), Look.Shape);
        PlanetMaterial->SetTextureParameterValue(Slots[Pass], Enqueue(Pass == 0 ? LandMap : ShapeMap, Paint));
    }
    PlanetMaterial->SetVectorParameterValue(TEXT("AirColor"), Look.Air);
    PlanetMaterial->SetScalarParameterValue(TEXT("Air"), Look.AirHeight);
    PlanetMaterial->SetScalarParameterValue(TEXT("AirDensity"), Look.AirDensity);
    PlanetMaterial->SetVectorParameterValue(TEXT("Shape"), Look.Shape);
    // Lights of towns on the night side. On a giant it is the lightning.
    PlanetMaterial->SetScalarParameterValue(TEXT("Lights"), Look.City > 0.0f || Kind == WorldKind::GasGiant ? 1.1f : 0.0f);
    World.Air = Look.Air;
    World.AirHeight = Look.AirHeight;
    World.AirDensity = Look.AirDensity;
    World.Shine = Look.Shine;
    World.Albedo = Look.Albedo;
}

void USwSkyPainter::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!IsPainting())
    {
        SetComponentTickEnabled(false);
        return;
    }
    UTextureRenderTarget2D* Target = Targets[0];
    UMaterialInstanceDynamic* Paint = Paints[0];
    UCanvas* Canvas = nullptr;
    FVector2D Size;
    FDrawToRenderTargetContext Context;
    UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Target, Canvas, Size, Context);
    if (Canvas)
    {
        const FVector2D Tile(Size.X / TilesX, Size.Y / TilesY);
        const FVector2D Step(1.0 / TilesX, 1.0 / TilesY);
        // A tile of the sky takes the graphics card about ten times as long as a tile of a world.
        const int32 Tiles = TilesPerFrame * (Target == Kept[SkyMap] ? 1 : 6);
        for (int32 i = 0; i < Tiles && NextTile < TilesX * TilesY; ++i, ++NextTile)
        {
            const FVector2D Cell(NextTile % TilesX, NextTile / TilesX);
            Canvas->K2_DrawMaterial(Paint, Cell * Tile, Tile, Cell * Step, Step);
        }
    }
    UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
    if (NextTile >= TilesX * TilesY)
    {
        NextTile = 0;
        Targets.RemoveAt(0);
        Paints.RemoveAt(0);
        UE_LOG(LogSpacewar, Log, TEXT("Seeded painting finished, %d left."), Paints.Num());
    }
}
