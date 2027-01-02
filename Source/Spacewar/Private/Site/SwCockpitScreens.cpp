// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwCockpitScreens.h"

#include "CanvasItem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/CanvasRenderTarget2D.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
const FLinearColor Amber(1.0f, 0.42f, 0.09f);
const FLinearColor Teal(0.10f, 0.72f, 0.60f);
const FLinearColor Dim(0.025f, 0.13f, 0.12f);
const FLinearColor White(0.72f, 0.80f, 0.76f);
const FLinearColor Alarm(1.0f, 0.06f, 0.03f);

void Line(UCanvas* C, FVector2D A, FVector2D B, const FLinearColor& Color, float Thick = 2.0f)
{
    FCanvasLineItem Item(A, B);
    Item.SetColor(Color);
    Item.LineThickness = Thick;
    C->DrawItem(Item);
}

void Oval(UCanvas* C, FVector2D Centre, FVector2D Radius, const FLinearColor& Color, float Thick = 2.0f, int32 Steps = 48)
{
    FVector2D Last = Centre + FVector2D(Radius.X, 0.0);
    for (int32 i = 1; i <= Steps; ++i)
    {
        const double A = UE_DOUBLE_TWO_PI * i / Steps;
        const FVector2D Next = Centre + FVector2D(FMath::Cos(A) * Radius.X, FMath::Sin(A) * Radius.Y);
        Line(C, Last, Next, Color, Thick);
        Last = Next;
    }
}

void Words(UCanvas* C, const FString& Text, FVector2D At, const FLinearColor& Color, float Scale, int32 Align = 0)
{
    UFont* Font = GEngine->GetLargeFont();
    Scale *= 1.75f;
    float W = 0.0f;
    float H = 0.0f;
    C->TextSize(Font, Text, W, H, Scale, Scale);
    FCanvasTextItem Item(FVector2D(At.X - (Align == 1 ? W * 0.5f : Align == 2 ? W : 0.0f), At.Y), FText::FromString(Text), Font, Color);
    Item.Scale = FVector2D(Scale, Scale);
    C->DrawItem(Item);
}

void Fill(UCanvas* C, FVector2D At, FVector2D Size, const FLinearColor& Color)
{
    FCanvasTileItem Item(At, Size, Color);
    Item.BlendMode = SE_BLEND_Opaque;
    C->DrawItem(Item);
}

void Bar(UCanvas* C, const TCHAR* Label, float Value, float Y, float Width, const FLinearColor& Color)
{
    Words(C, Label, FVector2D(50, Y - 10), White, 1.15f);
    constexpr int32 Blocks = 34;
    const float X0 = 270.0f;
    const float Step = (Width - X0 - 150.0f) / Blocks;
    for (int32 i = 0; i < Blocks; ++i)
    {
        Fill(C, FVector2D(X0 + Step * i, Y), FVector2D(Step * 0.68f, 20), i < FMath::RoundToInt(Value * Blocks) ? Color : Dim);
    }
    Words(C, FString::Printf(TEXT("%d"), FMath::RoundToInt(Value * 100.0f)), FVector2D(Width - 40, Y - 10), Color, 1.15f, 2);
}

FString Distance(double Metres)
{
    return Metres >= 100000.0 ? FString::Printf(TEXT("%.0f km"), Metres / 1000.0) : Metres >= 1000.0 ? FString::Printf(TEXT("%.1f km"), Metres / 1000.0) : FString::Printf(TEXT("%.0f m"), Metres);
}

UCanvasRenderTarget2D* MakeScreen(UObject* Owner, UStaticMeshComponent* Mesh, int32 W, int32 H)
{
    UCanvasRenderTarget2D* Target = UCanvasRenderTarget2D::CreateCanvasRenderTarget2D(Owner, UCanvasRenderTarget2D::StaticClass(), W, H);
    Target->ClearColor = FLinearColor(0.0012f, 0.0025f, 0.003f, 1.0f);
    if (Mesh)
    {
        if (UMaterialInstanceDynamic* Material = Mesh->CreateAndSetMaterialInstanceDynamic(0))
        {
            Material->SetTextureParameterValue(TEXT("Image"), Target);
        }
    }
    return Target;
}
} // namespace

void USwCockpitScreens::Attach(UStaticMeshComponent* Nav, UStaticMeshComponent* Flight, UStaticMeshComponent* Ship)
{
    NavTarget = MakeScreen(this, Nav, 1200, 720);
    FlightTarget = MakeScreen(this, Flight, 900, 720);
    ShipTarget = MakeScreen(this, Ship, 900, 720);
    NavTarget->OnCanvasRenderTargetUpdate.AddDynamic(this, &USwCockpitScreens::DrawNav);
    FlightTarget->OnCanvasRenderTargetUpdate.AddDynamic(this, &USwCockpitScreens::DrawFlight);
    ShipTarget->OnCanvasRenderTargetUpdate.AddDynamic(this, &USwCockpitScreens::DrawShip);
}

void USwCockpitScreens::Refresh(const FSwInstrumentData& InData, float DeltaTime)
{
    Data = InData;
    SinceRefresh += DeltaTime;
    if (SinceRefresh < 1.0f / 45.0f || !NavTarget)
    {
        return;
    }
    SinceRefresh = 0.0f;
    // One display per pass keeps the cost flat: each refreshes about 15 times a second.
    UCanvasRenderTarget2D* Screens[] = {NavTarget, FlightTarget, ShipTarget};
    Screens[NextScreen]->UpdateResource();
    NextScreen = (NextScreen + 1) % 3;
}

void USwCockpitScreens::DrawNav(UCanvas* C, int32 W, int32 H)
{
    const FVector2D Centre(W * 0.44, H * 0.53);
    double Reach = FMath::Max(4500.0, Data.ShipOnMap.Size() * 1.25);
    const double Scale = H * 0.47 / Reach;
    const FVector2D Squash(1.0, 0.66);
    auto ToScreen = [&](const FVector2D& P) { return Centre + FVector2D(P.X, P.Y) * Scale * Squash; };

    for (const double R : {static_cast<double>(Data.PlumbLossM), static_cast<double>(Data.PlumbTideM), 3200.0, 6000.0, 10000.0, 19000.0, 40000.0})
    {
        if (R < Reach * 1.4)
        {
            Oval(C, Centre, FVector2D(R, R) * Scale * Squash, R <= Data.PlumbTideM ? Alarm * 0.45f : R <= 3200.0 ? Amber * 0.35f : Dim * 2.0f, 2.0f);
        }
    }
    Oval(C, Centre, FVector2D(9, 7), Amber, 4.0f, 20);
    for (int32 i = 1; i < Data.Path.Num(); ++i)
    {
        if (i % 3 != 0)
        {
            Line(C, ToScreen(Data.Path[i - 1]), ToScreen(Data.Path[i]), Data.bWarning ? Alarm : Amber, 4.0f);
        }
    }
    for (const FVector2D& Hostile : Data.Hostiles)
    {
        const FVector2D P = ToScreen(Hostile);
        Line(C, P + FVector2D(-10, -10), P + FVector2D(10, 10), Alarm, 4.0f);
        Line(C, P + FVector2D(-10, 10), P + FVector2D(10, -10), Alarm, 4.0f);
    }
    const FVector2D Ship = ToScreen(Data.ShipOnMap);
    const FVector2D Nose = (Data.ShipHeading * Squash).GetSafeNormal();
    const FVector2D Side(-Nose.Y, Nose.X);
    Line(C, Ship + Nose * 20, Ship - Nose * 12 + Side * 11, White, 4.0f);
    Line(C, Ship + Nose * 20, Ship - Nose * 12 - Side * 11, White, 4.0f);
    Line(C, Ship - Nose * 12 + Side * 11, Ship - Nose * 12 - Side * 11, White, 4.0f);

    Words(C, TEXT("NAV"), FVector2D(34, 24), Teal, 1.6f);
    Words(C, Data.bPassage ? TEXT("IN PASSAGE") : *Data.SystemName.ToUpper(), FVector2D(W - 40, 28), Data.bPassage ? Amber : Teal, 1.3f, 2);
    if (!Data.AimedName.IsEmpty() && !Data.bPassage)
    {
        Words(C, *FString::Printf(TEXT("JUMP: %s"), *Data.AimedName.ToUpper()), FVector2D(W - 40, 78), Amber, 1.1f, 2);
        if (Data.JumpSpool01 > 0.0f) { Fill(C, FVector2D(W - 340, 126), FVector2D(300.0f * Data.JumpSpool01, 8), Amber); }
    }
    const float X = W - 40.0f;
    auto Row = [&](const TCHAR* Name, const FString& Value, float Y, const FLinearColor& Color) {
        Words(C, Name, FVector2D(W - 400, Y), Teal * 0.55f, 1.05f);
        Words(C, Value, FVector2D(X, Y - 4), Color, 1.25f, 2);
    };
    Row(TEXT("PLANET"), Distance(Data.AltitudeM), H - 250, Data.Heat01 > 0.0f ? Alarm : White);
    Row(TEXT("PLUMB"), Distance(Data.PlumbRangeM), H - 200, White);
    Row(TEXT("PULL"), FString::Printf(TEXT("%.1f g"), Data.PlumbPullMps2 / 9.81f), H - 150, Data.PlumbPullMps2 > 30.0f ? Alarm : White);
    Row(TEXT("CLOSEST"), Distance(Data.NearestPassM), H - 100, Data.bWarning ? Alarm : Amber);
}

void USwCockpitScreens::DrawFlight(UCanvas* C, int32 W, int32 H)
{
    const FVector2D Centre(W * 0.5, H * 0.5);
    Oval(C, Centre, FVector2D(225, 225), Dim * 3.0f, 3.0f);
    const double Roll = FMath::DegreesToRadians(-Data.RollDeg);
    auto Turn = [&](double X, double Y) { return Centre + FVector2D(X * FMath::Cos(Roll) - Y * FMath::Sin(Roll), X * FMath::Sin(Roll) + Y * FMath::Cos(Roll)); };
    const double Offset = FMath::Fmod(Data.PitchDeg, 10.0f) * 6.0;
    for (int32 i = -3; i <= 3; ++i)
    {
        const double Y = i * 60.0 + Offset;
        const bool bHorizon = FMath::IsNearlyZero(i * 10.0 - (Data.PitchDeg - FMath::Fmod(Data.PitchDeg, 10.0f)), 0.1);
        const double Half = bHorizon ? 165.0 : 70.0;
        Line(C, Turn(-Half, Y), Turn(-26, Y), bHorizon ? Amber : Teal, bHorizon ? 5.0f : 2.5f);
        Line(C, Turn(26, Y), Turn(Half, Y), bHorizon ? Amber : Teal, bHorizon ? 5.0f : 2.5f);
    }
    Line(C, Centre + FVector2D(-64, 0), Centre + FVector2D(-22, 0), White, 5.0f);
    Line(C, Centre + FVector2D(-22, 0), Centre + FVector2D(0, 18), White, 5.0f);
    Line(C, Centre + FVector2D(0, 18), Centre + FVector2D(22, 0), White, 5.0f);
    Line(C, Centre + FVector2D(22, 0), Centre + FVector2D(64, 0), White, 5.0f);

    Words(C, TEXT("FLIGHT"), FVector2D(28, 22), Amber, 1.6f);
    Words(C, Data.bAssist ? TEXT("ASSIST") : TEXT("FREE"), FVector2D(W - 28, 28), Data.bAssist ? Teal : Amber, 1.15f, 2);
    const bool bFast = Data.SpeedMps >= 10000.0f;
    Words(C, FString::Printf(TEXT("%.0f"), bFast ? Data.SpeedMps / 1000.0f : Data.SpeedMps), FVector2D(W * 0.5, H - 128), White, 2.3f, 1);
    Words(C, bFast ? TEXT("km/s") : TEXT("m/s"), FVector2D(W * 0.5, H - 46), Teal * 0.6f, 0.95f, 1);
    if (Data.Cruise != 0)
    {
        Words(C, TEXT("CRUISE"), FVector2D(W * 0.5, 28), Data.Cruise == 2 ? Teal : Amber, 1.15f, 1);
        Fill(C, FVector2D(W * 0.5 - 90, 76), FVector2D(180.0f * (Data.Cruise == 2 ? 1.0f : Data.Spool01), 8), Data.Cruise == 2 ? Teal : Amber);
    }
    Fill(C, FVector2D(50, 150), FVector2D(34, 420), Dim);
    Fill(C, FVector2D(50, 150 + 420 * (1.0f - Data.Thrust01)), FVector2D(34, 420 * Data.Thrust01), Teal);
    Fill(C, FVector2D(W - 84, 150), FVector2D(34, 420), Dim);
    Fill(C, FVector2D(W - 84, 150 + 420 * (1.0f - Data.Boost01)), FVector2D(34, 420 * Data.Boost01), Amber);
    Words(C, TEXT("DRIVE"), FVector2D(67, 584), Teal * 0.6f, 0.85f, 1);
    Words(C, TEXT("BOOST"), FVector2D(W - 67, 584), Teal * 0.6f, 0.85f, 1);
}

void USwCockpitScreens::DrawShip(UCanvas* C, int32 W, int32 H)
{
    Words(C, TEXT("SHIP"), FVector2D(28, 22), Amber, 1.6f);
    Words(C, Data.Hull01 > 0.3f ? TEXT("ALL STATIONS") : TEXT("HULL CRITICAL"), FVector2D(W - 28, 30), Data.Hull01 > 0.3f ? Teal * 0.6f : Alarm, 1.0f, 2);
    // Plan view of the Kestrel; the outline warms up as the hull fails.
    const FLinearColor Body = FMath::Lerp(Alarm, Teal, FMath::Clamp(Data.Hull01 * 1.3f, 0.0f, 1.0f));
    static const FVector2D Half[] = {{50, 0}, {35, 6.2}, {22, 9.4}, {7, 16}, {-10, 25}, {-23, 34.5}, {-31, 42}, {-35, 42}, {-37, 34}, {-38, 24}, {-42, 12}, {-44, 0}};
    auto Map = [&](const FVector2D& P, double Side) { return FVector2D(W * 0.5 + P.Y * Side * 4.6, 262 - P.X * 3.9); };
    for (const double Side : {-1.0, 1.0})
    {
        for (int32 i = 1; i < UE_ARRAY_COUNT(Half); ++i)
        {
            Line(C, Map(Half[i - 1], Side), Map(Half[i], Side), Body, 4.0f);
        }
    }
    Oval(C, FVector2D(W * 0.5, 262), FVector2D(250, 196), Teal * (0.08f + 0.7f * Data.Shield01), 2.0f + 4.0f * Data.Shield01);
    Bar(C, TEXT("HULL"), Data.Hull01, 490, W, Data.Hull01 > 0.3f ? Teal : Alarm);
    Bar(C, TEXT("SHIELD"), Data.Shield01, 532, W, Teal);
    // The chosen weapon and how ready it is.
    switch (Data.Weapon)
    {
    case 1: Bar(C, Data.bBeamLocked ? TEXT("COOLING") : TEXT("LASER"), 1.0f - Data.BeamHeat01, 574, W, Data.bBeamLocked ? Alarm : Amber); break;
    case 2: Bar(C, TEXT("RAILGUN"), Data.RailCharge01 > 0.0f ? Data.RailCharge01 : Data.RailReload01, 574, W, Data.RailCharge01 > 0.0f ? White : Amber); break;
    case 3: Bar(C, Data.Lock01 >= 1.0f ? TEXT("LOCKED") : TEXT("MISSILES"), static_cast<float>(Data.Missiles) / FMath::Max(1, Data.MissilesMax), 574, W, Data.Lock01 >= 1.0f ? Alarm : Amber); break;
    default: Bar(C, TEXT("BLASTERS"), 1.0f, 574, W, Amber); break;
    }
    if (Data.TargetRangeM >= 0.0f)
    {
        Bar(C, TEXT("HOSTILE"), Data.TargetHull01, 616, W, Alarm);
        Words(C, Distance(Data.TargetRangeM), FVector2D(W - 40, 656), White, 1.1f, 2);
    }
}
