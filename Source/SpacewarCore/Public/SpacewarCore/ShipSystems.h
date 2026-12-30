// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/CoreTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace SpacewarCore
{

// Initial 4 walkable compartments of the MV Kestrel-7 (Part 10.1).
enum class CompartmentId : uint32_t
{
    Cockpit = 0,
    Engineering = 1,
    CargoBay = 2,
    Airlock = 3
};

enum class ShipComponentType : uint32_t
{
    Reactor = 0,
    MainDrive = 1,
    ManeuveringRCS = 2,
    PowerDistribution = 3,
    ThermalRadiators = 4,
    LifeSupport = 5,
    Sensors = 6,
    ShieldGenerator = 7,
    WeaponArray = 8,
    HullPlating = 9
};

enum class DamageState : uint32_t
{
    Nominal = 0,
    Degraded = 1,
    Critical = 2,
    Offline = 3,
    Destroyed = 4
};

struct ShipComponent
{
    ComponentID id{};
    ShipComponentType type = ShipComponentType::HullPlating;
    CompartmentId compartment = CompartmentId::Engineering;
    std::string displayName;
    double health = 1.0;          // [0..1]
    DamageState damageState = DamageState::Nominal;
    double powerDrawKw = 10.0;
    double allocatedPowerKw = 10.0;
    int32_t priority = 3;         // 1 = highest (LifeSupport/PowerBus), 5 = lowest (optional/weapons)
    double heatGenKw = 2.0;
    bool bIsolated = false;
    bool bRequiresIsolationForRepair = false;
    bool bDiagnosed = false;
    bool bPowered = true;
    int32_t repairCostPartsPerFull = 10;
    int32_t repairDifficulty = 1; // 1 = simple, 2 = moderate, 3 = hazardous
};

struct ShipTelemetry
{
    double reactorMaxOutputKw = 0.0;
    double availablePowerKw = 0.0;
    double totalPowerDemandKw = 0.0;
    double totalPowerAllocatedKw = 0.0;
    double hullTemperatureK = 295.0;
    double ambientSpaceTempK = 4.0;
    double overheatThresholdK = 680.0;
    double criticalOverheatK = 850.0;
    double oxygenLevel = 1.0;     // [0..1]
    double shieldCharge = 1.0;    // [0..1]
    double hullIntegrity = 1.0;   // [0..1]
    bool bBrownoutActive = false;
    bool bOverheatWarning = false;
    bool bOxygenWarning = false;
};

// Manages ship components, priority-based power distribution, radiator thermal
// balance, oxygen/shield simulation consequences, and physical repair workflow.
class SPACEWARCORE_API ShipSystemsManager
{
public:
    ShipSystemsManager();

    // Populates the default MV Kestrel-7 Class-IV Survey Cutter loadout.
    void InitializeDefaultKestrel7();

    const std::vector<ShipComponent>& GetComponents() const { return components_; }
    std::vector<ShipComponent>& GetMutableComponents() { return components_; }
    const ShipTelemetry& GetTelemetry() const { return telemetry_; }

    ShipComponent* FindComponent(ComponentID id);
    const ShipComponent* FindComponent(ComponentID id) const;
    ShipComponent* FindByType(ShipComponentType type);
    const ShipComponent* FindByType(ShipComponentType type) const;

    // Steps power allocation, thermal balance, oxygen reserves, and shield recharge.
    void Update(double dtSeconds, double externalPropulsionHeatWatts = 0.0);

    // Applies damage to a component (e.g., combat hit, hazard, overheat).
    bool ApplyDamage(ComponentID id, double damageAmount);

    // Physical maintenance sequence (Part 10.4): Diagnose -> Isolate -> Repair -> Re-enable.
    bool DiagnoseComponent(ComponentID id);
    bool IsolateComponent(ComponentID id, bool isolated);
    bool SetPriority(ComponentID id, int32_t newPriority);
    // Returns true if repair applied; deducts consumed parts from ioAvailableParts.
    bool RepairComponent(ComponentID id, int32_t& ioAvailableParts, double repairAmount);

    // Live simulation consequences derived directly from condition & allocated power.
    double GetMainDriveEfficiency() const;
    double GetRCSEfficiency() const;
    double GetSensorRangeMultiplier() const;
    double GetShieldRegenRate() const;
    double GetOxygenLevel() const { return telemetry_.oxygenLevel; }
    double GetHullIntegrity() const;

    void SetHullTemperatureK(double tempK) { telemetry_.hullTemperatureK = tempK; }
    void SetOxygenLevel(double level) { telemetry_.oxygenLevel = level; }
    void SetShieldCharge(double charge) { telemetry_.shieldCharge = charge; }

    static DamageState ComputeDamageState(double health, bool isolated, bool powered);

private:
    void RecomputePowerAllocation();
    void RecomputeHealthMetrics();

    std::vector<ShipComponent> components_;
    ShipTelemetry telemetry_{};
    double baseReactorOutputKw_ = 120.0;
};

} // namespace SpacewarCore
