// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarMenuOverlayRenderer.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "SpacewarCore/StreamingSystem.h"
#include "SpacewarStarSystemActor.h"
#include "SpacewarUniverseSubsystem.h"

namespace SpacewarMenuDraw
{

const FLinearColor kScrimBg(0.005f, 0.010f, 0.018f, 0.68f);
const FLinearColor kModalBg(0.012f, 0.024f, 0.038f, 0.94f);
const FLinearColor kHeaderBg(0.024f, 0.048f, 0.070f, 0.92f);
const FLinearColor kRowBg(0.018f, 0.036f, 0.054f, 0.78f);
const FLinearColor kRowSelectedBg(0.95f, 0.67f, 0.25f, 0.20f);
const FLinearColor kTelemetryBg(0.010f, 0.020f, 0.032f, 0.90f);
const FLinearColor kTeal(0.28f, 0.90f, 0.84f, 1.0f);
const FLinearColor kTealBorder(0.24f, 0.78f, 0.74f, 0.78f);
const FLinearColor kTealDim(0.20f, 0.58f, 0.56f, 0.45f);
const FLinearColor kAmber(0.95f, 0.67f, 0.25f, 1.0f);
const FLinearColor kAmberDim(0.95f, 0.67f, 0.25f, 0.62f);
const FLinearColor kChalk(0.84f, 0.90f, 0.92f, 0.95f);
const FLinearColor kMuted(0.50f, 0.60f, 0.64f, 0.85f);
const FLinearColor kShadow(0.0f, 0.0f, 0.0f, 0.80f);

struct FMenuGeometry
{
    FBox2D ModalRect = FBox2D(ForceInit);
    FBox2D HeaderRect = FBox2D(ForceInit);
    double RowsTopY = 0.0;
    double RowHeight = 38.0;
    double RowGap = 6.0;
    double RowLeftX = 0.0;
    double RowWidth = 0.0;
    FBox2D StatusRect = FBox2D(ForceInit);
    FBox2D TelemetryRect = FBox2D(ForceInit);
};

FMenuGeometry ComputeMenuGeometry(const FBox2D& ViewportBounds)
{
    FMenuGeometry G;
    const FVector2D ViewSize = ViewportBounds.GetSize();
    const double SafeW = FMath::Max(640.0, ViewSize.X);
    const double SafeH = FMath::Max(480.0, ViewSize.Y);
    const FVector2D Center = ViewportBounds.Min + FVector2D(SafeW * 0.5, SafeH * 0.5);

    const double ModalW = FMath::Clamp(SafeW * 0.50, 560.0, 720.0);
    const double ModalH = FMath::Clamp(SafeH * 0.68, 468.0, 520.0);
    G.ModalRect = FBox2D(
        Center - FVector2D(ModalW * 0.5, ModalH * 0.5),
        Center + FVector2D(ModalW * 0.5, ModalH * 0.5));

    const double Pad = 16.0;
    G.HeaderRect = FBox2D(
        G.ModalRect.Min + FVector2D(Pad, Pad),
        FVector2D(G.ModalRect.Max.X - Pad, G.ModalRect.Min.Y + Pad + 54.0));

    G.RowLeftX = G.ModalRect.Min.X + Pad;
    G.RowWidth = ModalW - Pad * 2.0;
    G.RowsTopY = G.HeaderRect.Max.Y + 14.0;
    G.RowHeight = 36.0;
    G.RowGap = 6.0;

    const double RowsBottomY = G.RowsTopY + FSpacewarMenuOverlayRenderer::kMenuRowCount * (G.RowHeight + G.RowGap);
    G.StatusRect = FBox2D(
        FVector2D(G.RowLeftX, RowsBottomY + 4.0),
        FVector2D(G.RowLeftX + G.RowWidth, RowsBottomY + 30.0));

    G.TelemetryRect = FBox2D(
        FVector2D(G.RowLeftX, G.StatusRect.Max.Y + 10.0),
        FVector2D(G.RowLeftX + G.RowWidth, G.ModalRect.Max.Y - 34.0));

    return G;
}

void DrawRect(UCanvas* Canvas, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
{
    if (!Canvas || Size.X <= 0.0 || Size.Y <= 0.0)
    {
        return;
    }
    FCanvasTileItem Tile(Pos, Size, Color);
    Tile.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Tile);
}

void DrawBox(UCanvas* Canvas, const FVector2D& Pos, const FVector2D& Size, float Thickness, const FLinearColor& Color)
{
    if (!Canvas || Size.X <= 0.0 || Size.Y <= 0.0)
    {
        return;
    }
    FCanvasBoxItem Box(Pos, Size);
    Box.SetColor(Color);
    Box.LineThickness = Thickness;
    Box.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Box);
}

void DrawLine(UCanvas* Canvas, const FVector2D& A, const FVector2D& B, float Thickness, const FLinearColor& Color)
{
    if (!Canvas)
    {
        return;
    }
    FCanvasLineItem Line(A, B);
    Line.SetColor(Color);
    Line.LineThickness = Thickness;
    Line.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Line);
}

void DrawText(
    UCanvas* Canvas,
    UFont* Font,
    const FString& Text,
    const FVector2D& Pos,
    const FLinearColor& Color,
    float Scale = 1.0f,
    bool bCenterX = false)
{
    if (!Canvas || !Font || Text.IsEmpty())
    {
        return;
    }
    FCanvasTextItem Item(Pos, FText::FromString(Text), Font, Color);
    Item.Scale = FVector2D(Scale, Scale);
    Item.bCentreX = bCenterX;
    Item.EnableShadow(kShadow, FVector2D(1.0, 1.0));
    Canvas->DrawItem(Item);
}

FString Truncate(UCanvas* Canvas, UFont* Font, const FString& Text, float MaxWidthPx, float Scale)
{
    if (!Canvas || !Font || Text.IsEmpty() || MaxWidthPx <= 24.0f)
    {
        return Text;
    }
    float W = 0.0f;
    float H = 0.0f;
    Canvas->StrLen(Font, FStringView(Text), W, H);
    if (W * Scale <= MaxWidthPx)
    {
        return Text;
    }
    FString Out = Text;
    while (Out.Len() > 4)
    {
        Out.LeftChopInline(1, EAllowShrinking::No);
        const FString Cand = Out + TEXT("...");
        Canvas->StrLen(Font, FStringView(Cand), W, H);
        if (W * Scale <= MaxWidthPx)
        {
            return Cand;
        }
    }
    return Out;
}

void DrawCornerAccents(UCanvas* Canvas, const FBox2D& Rect, float LenPx, const FLinearColor& Color)
{
    const FVector2D TL = Rect.Min;
    const FVector2D TR(Rect.Max.X, Rect.Min.Y);
    const FVector2D BL(Rect.Min.X, Rect.Max.Y);
    const FVector2D BR = Rect.Max;

    DrawLine(Canvas, TL, TL + FVector2D(LenPx, 0.0), 2.2f, Color);
    DrawLine(Canvas, TL, TL + FVector2D(0.0, LenPx), 2.2f, Color);

    DrawLine(Canvas, TR, TR + FVector2D(-LenPx, 0.0), 2.2f, Color);
    DrawLine(Canvas, TR, TR + FVector2D(0.0, LenPx), 2.2f, Color);

    DrawLine(Canvas, BL, BL + FVector2D(LenPx, 0.0), 2.2f, Color);
    DrawLine(Canvas, BL, BL + FVector2D(0.0, -LenPx), 2.2f, Color);

    DrawLine(Canvas, BR, BR + FVector2D(-LenPx, 0.0), 2.2f, Color);
    DrawLine(Canvas, BR, BR + FVector2D(0.0, -LenPx), 2.2f, Color);
}

int32 WrapIndex(int32 Current, int32 Delta, int32 Count)
{
    if (Count <= 0)
    {
        return 0;
    }
    return ((Current + Delta) % Count + Count) % Count;
}

} // namespace SpacewarMenuDraw

void FSpacewarMenuOverlayRenderer::ToggleMenu(FSpacewarMenuState& State)
{
    State.bMenuOpen = !State.bMenuOpen;
    if (State.bMenuOpen)
    {
        State.SelectedRowIndex = FMath::Clamp(State.SelectedRowIndex, 0, kMenuRowCount - 1);
    }
}

void FSpacewarMenuOverlayRenderer::MoveSelection(FSpacewarMenuState& State, int32 Delta)
{
    State.SelectedRowIndex = SpacewarMenuDraw::WrapIndex(State.SelectedRowIndex, Delta, kMenuRowCount);
}

bool FSpacewarMenuOverlayRenderer::SelectRowByNumber(
    FSpacewarMenuState& State,
    int32 RowNumber1To6,
    const FSpacewarMenuCallbacks& Callbacks,
    bool bActivateImmediately)
{
    const int32 RowIdx = RowNumber1To6 - 1;
    if (RowIdx < 0 || RowIdx >= kMenuRowCount)
    {
        return false;
    }
    State.SelectedRowIndex = RowIdx;
    if (bActivateImmediately)
    {
        return ActivateSelectedRow(State, Callbacks, 1);
    }
    return true;
}

bool FSpacewarMenuOverlayRenderer::ActivateSelectedRow(
    FSpacewarMenuState& State,
    const FSpacewarMenuCallbacks& Callbacks,
    int32 CycleDir)
{
    const int32 Step = (CycleDir < 0) ? -1 : 1;
    const ESpacewarMenuItem Item = static_cast<ESpacewarMenuItem>(
        FMath::Clamp(State.SelectedRowIndex, 0, kMenuRowCount - 1));

    switch (Item)
    {
    case ESpacewarMenuItem::ResumeFlight:
    {
        State.bMenuOpen = false;
        State.bIsInitialStartScreen = false;
        if (Callbacks.OnResume)
        {
            Callbacks.OnResume();
        }
        return true;
    }

    case ESpacewarMenuItem::SaveProgress:
    {
        FString SaveStatus = TEXT("ASYNC SAVE DISPATCHED");
        bool bSaved = false;
        if (Callbacks.OnSaveProgress)
        {
            bSaved = Callbacks.OnSaveProgress(SaveStatus);
        }
        State.StatusMessage = bSaved ? SaveStatus : (SaveStatus.IsEmpty() ? TEXT("SAVE CALLBACK UNBOUND") : SaveStatus);
        State.StatusMessageTimerSec = 4.0f;
        return bSaved;
    }

    case ESpacewarMenuItem::GraphicsPreset:
    {
        State.GraphicsPresetIndex = SpacewarMenuDraw::WrapIndex(State.GraphicsPresetIndex, Step, 4);
        const FString PresetName = GetGraphicsPresetName(State.GraphicsPresetIndex);
        State.Telemetry.GraphicsPresetLabel = PresetName;

        FString Summary;
        if (Callbacks.OnGraphicsPresetChanged)
        {
            Callbacks.OnGraphicsPresetChanged(State.GraphicsPresetIndex, Summary);
        }
        if (!Summary.IsEmpty())
        {
            State.Telemetry.ScalabilitySummary = Summary;
        }
        State.StatusMessage = FString::Printf(TEXT("GRAPHICS PRESET -> %s"), *PresetName);
        State.StatusMessageTimerSec = 3.5f;
        return true;
    }

    case ESpacewarMenuItem::CameraChaseDistance:
    {
        State.ChaseDistancePresetIndex = SpacewarMenuDraw::WrapIndex(State.ChaseDistancePresetIndex, Step, 3);
        const float DistCm = GetChaseDistanceCmForIndex(State.ChaseDistancePresetIndex);
        if (Callbacks.OnChaseDistanceChanged)
        {
            Callbacks.OnChaseDistanceChanged(DistCm);
        }
        State.StatusMessage = FString::Printf(TEXT("3P CHASE CAMERA DISTANCE -> %.0f CM"), DistCm);
        State.StatusMessageTimerSec = 3.5f;
        return true;
    }

    case ESpacewarMenuItem::FirstPersonFov:
    {
        State.FovPresetIndex = SpacewarMenuDraw::WrapIndex(State.FovPresetIndex, Step, 3);
        const float FovDeg = GetFirstPersonFovDegForIndex(State.FovPresetIndex);
        if (Callbacks.OnFirstPersonFovChanged)
        {
            Callbacks.OnFirstPersonFovChanged(FovDeg);
        }
        State.StatusMessage = FString::Printf(TEXT("1P COCKPIT FOV -> %.0f DEG"), FovDeg);
        State.StatusMessageTimerSec = 3.5f;
        return true;
    }

    case ESpacewarMenuItem::FlightAssistDefault:
    {
        State.bFlightAssistDefault = !State.bFlightAssistDefault;
        if (Callbacks.OnFlightAssistDefaultChanged)
        {
            Callbacks.OnFlightAssistDefaultChanged(State.bFlightAssistDefault);
        }
        State.StatusMessage = State.bFlightAssistDefault
            ? TEXT("FLIGHT ASSIST DEFAULT -> ENGAGED (DAMPED)")
            : TEXT("FLIGHT ASSIST DEFAULT -> OFF (PURE NEWTONIAN)");
        State.StatusMessageTimerSec = 3.5f;
        return true;
    }

    default:
        return false;
    }
}

void FSpacewarMenuOverlayRenderer::TickStatusTimer(FSpacewarMenuState& State, float DeltaTime)
{
    if (State.StatusMessageTimerSec > 0.0f && DeltaTime > 0.0f)
    {
        State.StatusMessageTimerSec = FMath::Max(0.0f, State.StatusMessageTimerSec - DeltaTime);
        if (State.StatusMessageTimerSec <= 0.0f)
        {
            State.StatusMessage.Empty();
        }
    }
}

FSpacewarMenuPerfTelemetry FSpacewarMenuOverlayRenderer::GatherPerfTelemetry(
    UWorld* World,
    USpacewarUniverseSubsystem* UniverseSubsystem,
    float SmoothedDeltaTimeSec)
{
    FSpacewarMenuPerfTelemetry Out;
    const float SafeDt = FMath::Max(1.0e-4f, SmoothedDeltaTimeSec);
    Out.FrameTimeMs = SafeDt * 1000.0f;
    Out.Fps = 1.0f / SafeDt;

    if (UniverseSubsystem)
    {
        Out.ActiveSystemName = UniverseSubsystem->GetActiveSystemName();
        Out.ActivePlanets = UniverseSubsystem->GetActivePlanetCount();

        if (const SpacewarCore::SpatialStreamingManager* Stream = UniverseSubsystem->GetStreamingManager())
        {
            const SpacewarCore::StreamingTelemetry& Tel = Stream->GetTelemetry();
            Out.LoadedSectors = static_cast<int32>(Tel.loadedCells);
            Out.CachedSectors = static_cast<int32>(Tel.cachedCells);
        }
    }

    if (World)
    {
        for (TActorIterator<ASpacewarStarSystemActor> It(World); It; ++It)
        {
            Out.ActiveAsteroids += It->GetAsteroidInstanceCount();
        }
    }

    return Out;
}

float FSpacewarMenuOverlayRenderer::GetChaseDistanceCmForIndex(int32 Index)
{
    static constexpr float kDistances[3] = {800.0f, 1400.0f, 2200.0f};
    return kDistances[FMath::Clamp(Index, 0, 2)];
}

float FSpacewarMenuOverlayRenderer::GetFirstPersonFovDegForIndex(int32 Index)
{
    static constexpr float kFovs[3] = {75.0f, 90.0f, 105.0f};
    return kFovs[FMath::Clamp(Index, 0, 2)];
}

FString FSpacewarMenuOverlayRenderer::GetGraphicsPresetName(int32 Index)
{
    switch (FMath::Clamp(Index, 0, 3))
    {
    case 0: return TEXT("LOW");
    case 1: return TEXT("MEDIUM");
    case 2: return TEXT("HIGH");
    case 3:
    default: return TEXT("ULTRA");
    }
}

void FSpacewarMenuOverlayRenderer::DrawMenuOverlay(
    UCanvas* Canvas,
    UFont* Font,
    const FBox2D& ViewportBounds,
    const FSpacewarMenuState& State)
{
    if (!Canvas || !State.bMenuOpen)
    {
        return;
    }

    UFont* EffectiveFont = Font ? Font : (GEngine ? GEngine->GetSmallFont() : nullptr);
    const SpacewarMenuDraw::FMenuGeometry G = SpacewarMenuDraw::ComputeMenuGeometry(ViewportBounds);

    // Full-screen dim scrim + centered Vector Glass modal console
    SpacewarMenuDraw::DrawRect(Canvas, ViewportBounds.Min, ViewportBounds.GetSize(), SpacewarMenuDraw::kScrimBg);
    SpacewarMenuDraw::DrawRect(Canvas, G.ModalRect.Min, G.ModalRect.GetSize(), SpacewarMenuDraw::kModalBg);
    SpacewarMenuDraw::DrawBox(Canvas, G.ModalRect.Min, G.ModalRect.GetSize(), 1.5f, SpacewarMenuDraw::kTealBorder);
    SpacewarMenuDraw::DrawCornerAccents(Canvas, G.ModalRect, 18.0f, SpacewarMenuDraw::kAmber);

    // Header Bar
    SpacewarMenuDraw::DrawRect(Canvas, G.HeaderRect.Min, G.HeaderRect.GetSize(), SpacewarMenuDraw::kHeaderBg);
    SpacewarMenuDraw::DrawBox(Canvas, G.HeaderRect.Min, G.HeaderRect.GetSize(), 1.1f, SpacewarMenuDraw::kAmberDim);

    const FString Title = State.bIsInitialStartScreen
        ? TEXT("SPACE WAR  //  MV KESTREL-7 SURVEY LAUNCH")
        : TEXT("SPACE WAR  //  FLIGHT OPERATIONS & SETTINGS");
    SpacewarMenuDraw::DrawText(Canvas, EffectiveFont, Title, G.HeaderRect.Min + FVector2D(14.0, 9.0), SpacewarMenuDraw::kAmber, 1.12f);

    const FString SubTitle = State.Telemetry.ActiveSystemName.IsEmpty()
        ? TEXT("INDUSTRIAL CELESTIAL CARTOGRAPHY  |  [ESC] RESUME")
        : FString::Printf(TEXT("ACTIVE SYSTEM: %s  |  [ESC] RESUME"), *State.Telemetry.ActiveSystemName);
    SpacewarMenuDraw::DrawText(Canvas, EffectiveFont, SubTitle, G.HeaderRect.Min + FVector2D(14.0, 31.0), SpacewarMenuDraw::kTeal, 0.88f);

    // 6 Keyboard-Navigable Menu Rows
    const FString PresetLabel = State.Telemetry.GraphicsPresetLabel.IsEmpty()
        ? GetGraphicsPresetName(State.GraphicsPresetIndex)
        : State.Telemetry.GraphicsPresetLabel;
    const FString RowLabels[kMenuRowCount] = {
        State.bIsInitialStartScreen ? TEXT("START SURVEY") : TEXT("RESUME FLIGHT"),
        TEXT("SAVE PROGRESS"),
        TEXT("GRAPHICS PRESET"),
        TEXT("3P CAMERA CHASE DISTANCE"),
        TEXT("1P COCKPIT FOV"),
        TEXT("FLIGHT ASSIST DEFAULT")
    };
    const FString RowValues[kMenuRowCount] = {
        TEXT("[ENTER]"),
        TEXT("ASYNC SLOT"),
        FString::Printf(TEXT("< %s >"), *PresetLabel),
        FString::Printf(TEXT("< %.0f CM >"), GetChaseDistanceCmForIndex(State.ChaseDistancePresetIndex)),
        FString::Printf(TEXT("< %.0f DEG >"), GetFirstPersonFovDegForIndex(State.FovPresetIndex)),
        State.bFlightAssistDefault ? TEXT("< ON / DAMPED >") : TEXT("< OFF / NEWTONIAN >")
    };

    for (int32 i = 0; i < kMenuRowCount; ++i)
    {
        const double RowY = G.RowsTopY + i * (G.RowHeight + G.RowGap);
        const FVector2D RowPos(G.RowLeftX, RowY);
        const FVector2D RowSize(G.RowWidth, G.RowHeight);
        const bool bSelected = (i == State.SelectedRowIndex);

        SpacewarMenuDraw::DrawRect(Canvas, RowPos, RowSize, bSelected ? SpacewarMenuDraw::kRowSelectedBg : SpacewarMenuDraw::kRowBg);
        SpacewarMenuDraw::DrawBox(Canvas, RowPos, RowSize, bSelected ? 1.6f : 1.0f, bSelected ? SpacewarMenuDraw::kAmber : SpacewarMenuDraw::kTealDim);

        const FString LeftStr = FString::Printf(TEXT("%s [%d]  %s"), bSelected ? TEXT(">") : TEXT(" "), i + 1, *RowLabels[i]);
        SpacewarMenuDraw::DrawText(
            Canvas,
            EffectiveFont,
            LeftStr,
            RowPos + FVector2D(12.0, 10.0),
            bSelected ? SpacewarMenuDraw::kAmber : SpacewarMenuDraw::kChalk,
            0.96f);

        const FVector2D ValuePos(RowPos.X + G.RowWidth - 196.0, RowPos.Y + 10.0);
        SpacewarMenuDraw::DrawText(
            Canvas,
            EffectiveFont,
            RowValues[i],
            ValuePos,
            bSelected ? SpacewarMenuDraw::kAmber : SpacewarMenuDraw::kTeal,
            0.92f);
    }

    // Status Feedback Banner
    SpacewarMenuDraw::DrawRect(Canvas, G.StatusRect.Min, G.StatusRect.GetSize(), SpacewarMenuDraw::kTelemetryBg);
    SpacewarMenuDraw::DrawBox(Canvas, G.StatusRect.Min, G.StatusRect.GetSize(), 1.0f, State.StatusMessage.IsEmpty() ? SpacewarMenuDraw::kTealDim : SpacewarMenuDraw::kAmberDim);
    const FString BannerText = State.StatusMessage.IsEmpty()
        ? TEXT("SYSTEM READY // USE UP/DOWN OR 1-6, ENTER TO ACTIVATE, LEFT/RIGHT TO CYCLE")
        : State.StatusMessage;
    SpacewarMenuDraw::DrawText(
        Canvas,
        EffectiveFont,
        SpacewarMenuDraw::Truncate(Canvas, EffectiveFont, BannerText, static_cast<float>(G.RowWidth - 20.0), 0.84f),
        FVector2D(G.StatusRect.GetCenter().X, G.StatusRect.Min.Y + 6.0),
        State.StatusMessage.IsEmpty() ? SpacewarMenuDraw::kMuted : SpacewarMenuDraw::kAmber,
        0.84f,
        true);

    // Live Performance Telemetry Strip
    SpacewarMenuDraw::DrawRect(Canvas, G.TelemetryRect.Min, G.TelemetryRect.GetSize(), SpacewarMenuDraw::kTelemetryBg);
    SpacewarMenuDraw::DrawBox(Canvas, G.TelemetryRect.Min, G.TelemetryRect.GetSize(), 1.1f, SpacewarMenuDraw::kTealBorder);

    const FString PerfHeader = TEXT("LIVE PERFORMANCE TELEMETRY");
    SpacewarMenuDraw::DrawText(Canvas, EffectiveFont, PerfHeader, G.TelemetryRect.Min + FVector2D(10.0, 6.0), SpacewarMenuDraw::kAmber, 0.84f);

    const FString PerfLine1 = FString::Printf(
        TEXT("FPS: %.1f   |   FRAME: %.2f ms   |   SECTORS: %d LOADED / %d CACHED   |   BODIES: %d PLANETS / %d ASTEROIDS"),
        State.Telemetry.Fps,
        State.Telemetry.FrameTimeMs,
        State.Telemetry.LoadedSectors,
        State.Telemetry.CachedSectors,
        State.Telemetry.ActivePlanets,
        State.Telemetry.ActiveAsteroids);
    SpacewarMenuDraw::DrawText(
        Canvas,
        EffectiveFont,
        SpacewarMenuDraw::Truncate(Canvas, EffectiveFont, PerfLine1, static_cast<float>(G.RowWidth - 20.0), 0.82f),
        G.TelemetryRect.Min + FVector2D(10.0, 24.0),
        SpacewarMenuDraw::kTeal,
        0.82f);

    const FString ScalabilityLine = State.Telemetry.ScalabilitySummary.IsEmpty()
        ? FString::Printf(TEXT("ACTIVE QUALITY PROFILE: %s"), *PresetLabel)
        : State.Telemetry.ScalabilitySummary;
    SpacewarMenuDraw::DrawText(
        Canvas,
        EffectiveFont,
        SpacewarMenuDraw::Truncate(Canvas, EffectiveFont, ScalabilityLine, static_cast<float>(G.RowWidth - 20.0), 0.78f),
        G.TelemetryRect.Min + FVector2D(10.0, 42.0),
        SpacewarMenuDraw::kChalk,
        0.78f);

    // Footer keybind strip
    SpacewarMenuDraw::DrawText(
        Canvas,
        EffectiveFont,
        TEXT("[UP/DOWN] SELECT   |   [1-6] ROW   |   [ENTER / LEFT / RIGHT] ACTIVATE   |   [ESC] RESUME"),
        FVector2D(G.ModalRect.GetCenter().X, G.ModalRect.Max.Y - 22.0),
        SpacewarMenuDraw::kMuted,
        0.80f,
        true);
}

int32 FSpacewarMenuOverlayRenderer::HitTestMenuRow(const FBox2D& ViewportBounds, const FVector2D& ScreenPosition)
{
    const SpacewarMenuDraw::FMenuGeometry G = SpacewarMenuDraw::ComputeMenuGeometry(ViewportBounds);
    for (int32 i = 0; i < kMenuRowCount; ++i)
    {
        const double RowY = G.RowsTopY + i * (G.RowHeight + G.RowGap);
        const FBox2D RowRect(
            FVector2D(G.RowLeftX, RowY),
            FVector2D(G.RowLeftX + G.RowWidth, RowY + G.RowHeight));
        if (RowRect.IsInside(ScreenPosition))
        {
            return i;
        }
    }
    return INDEX_NONE;
}
