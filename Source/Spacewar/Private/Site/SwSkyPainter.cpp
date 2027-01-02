// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwSkyPainter.h"

#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Spacewar.h"
#include "SpacewarCore/DeterministicRng.h"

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
    SkyMaterial->SetTextureParameterValue(TEXT("Gas"), Enqueue(Paint));
}

UTextureRenderTarget2D* USwSkyPainter::Enqueue(UMaterialInstanceDynamic* Paint)
{
    UTextureRenderTarget2D* Target = UKismetRenderingLibrary::CreateRenderTarget2D(this, 4096, 2048, RTF_RGBA16f);
    Target->AddressX = TA_Wrap;
    Targets.Add(Target);
    Paints.Add(Paint);
    SetComponentTickEnabled(true);
    return Target;
}

void USwSkyPainter::PaintPlanet(uint64 PlanetSeed, UMaterialInstanceDynamic* PlanetMaterial)
{
    UMaterialInterface* PaintMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/M_PlanetPaint.M_PlanetPaint"));
    if (!PaintMaterial || !PlanetMaterial)
    {
        return;
    }
    struct FWorldLook { FLinearColor Deep, Shallow, Lush, Arid, Rock, Air; float Sea, Ice, Clouds; };
    static const FWorldLook Looks[] = {
        {{0.006f, 0.022f, 0.055f}, {0.02f, 0.13f, 0.15f}, {0.045f, 0.075f, 0.022f}, {0.26f, 0.17f, 0.085f}, {0.12f, 0.10f, 0.085f}, {0.18f, 0.42f, 1.0f}, 0.488f, 1.0f, 0.47f},  // ocean world
        {{0.010f, 0.045f, 0.050f}, {0.05f, 0.18f, 0.14f}, {0.10f, 0.045f, 0.05f}, {0.30f, 0.14f, 0.08f}, {0.13f, 0.09f, 0.08f}, {0.34f, 0.42f, 0.80f}, 0.50f, 0.8f, 0.46f},    // red gardens
        {{0.16f, 0.085f, 0.045f}, {0.24f, 0.13f, 0.07f}, {0.27f, 0.13f, 0.06f}, {0.40f, 0.22f, 0.11f}, {0.16f, 0.085f, 0.06f}, {0.75f, 0.52f, 0.36f}, 0.42f, 0.5f, 0.22f},    // rust desert
        {{0.10f, 0.17f, 0.24f}, {0.30f, 0.42f, 0.50f}, {0.46f, 0.54f, 0.60f}, {0.58f, 0.62f, 0.66f}, {0.20f, 0.22f, 0.25f}, {0.30f, 0.52f, 1.0f}, 0.47f, 1.0f, 0.36f}};        // ice
    FSkyRandom Random{PlanetSeed};
    const FWorldLook& Choice = Looks[static_cast<int32>(Random.Next() * UE_ARRAY_COUNT(Looks)) % UE_ARRAY_COUNT(Looks)];
    const float Seed = static_cast<float>(Random.Range(1.0, 60.0));
    const float Sea = Choice.Sea + static_cast<float>(Random.Range(-0.02, 0.02));
    const TCHAR* Slots[] = {TEXT("Surf"), TEXT("Aux")};
    for (int32 Pass = 0; Pass < 2; ++Pass)
    {
        UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(PaintMaterial, this);
        Paint->SetScalarParameterValue(TEXT("Pass"), static_cast<float>(Pass));
        Paint->SetScalarParameterValue(TEXT("Seed"), Seed);
        Paint->SetScalarParameterValue(TEXT("Sea"), Sea);
        Paint->SetScalarParameterValue(TEXT("Ice"), Choice.Ice);
        Paint->SetScalarParameterValue(TEXT("Clouds"), Choice.Clouds);
        Paint->SetScalarParameterValue(TEXT("City"), 1.0f);
        Paint->SetVectorParameterValue(TEXT("Deep"), Choice.Deep);
        Paint->SetVectorParameterValue(TEXT("Shallow"), Choice.Shallow);
        Paint->SetVectorParameterValue(TEXT("Lush"), Choice.Lush);
        Paint->SetVectorParameterValue(TEXT("Arid"), Choice.Arid);
        Paint->SetVectorParameterValue(TEXT("Rock"), Choice.Rock);
        PlanetMaterial->SetTextureParameterValue(Slots[Pass], Enqueue(Paint));
    }
    PlanetMaterial->SetVectorParameterValue(TEXT("AirColor"), Choice.Air);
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
        for (int32 i = 0; i < TilesPerFrame && NextTile < TilesX * TilesY; ++i, ++NextTile)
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
