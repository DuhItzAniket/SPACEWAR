// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/ShipSystems.h"

#include <algorithm>
#include <cmath>

namespace SpacewarCore
{
namespace
{

double Clamp(double v, double lo, double hi)
{
    return std::max(lo, std::min(hi, v));
}

} // namespace

ShipSystemsManager::ShipSystemsManager()
{
    InitializeDefaultKestrel7();
}

void ShipSystemsManager::InitializeDefaultKestrel7()
{
    components_.clear();
    telemetry_ = ShipTelemetry{};
    baseReactorOutputKw_ = 120.0;

    auto add = [&](uint64_t id, ShipComponentType type, CompartmentId comp, const char* name,
                   double powerKw, int32_t priority, double heatKw, bool requiresIso, int32_t parts, int32_t diff) {
        ShipComponent c;
        c.id = ComponentID(id);
        c.type = type;
        c.compartment = comp;
        c.displayName = name;
        c.health = 1.0;
        c.damageState = DamageState::Nominal;
        c.powerDrawKw = powerKw;
        c.allocatedPowerKw = powerKw;
        c.priority = priority;
        c.heatGenKw = heatKw;
        c.bIsolated = false;
        c.bRequiresIsolationForRepair = requiresIso;
        c.bDiagnosed = false;
        c.bPowered = true;
        c.repairCostPartsPerFull = parts;
        c.repairDifficulty = diff;
        components_.push_back(c);
    };

    add(101, ShipComponentType::Reactor,           CompartmentId::Engineering, "Fusion Core Reactor",      0.0,  1, 18.0, true,  20, 3);
    add(102, ShipComponentType::PowerDistribution, CompartmentId::Engineering, "Main Power Bus",           4.0,  1,  3.0, true,  10, 2);
    add(103, ShipComponentType::LifeSupport,       CompartmentId::CargoBay,    "O2 Scrubber & Life Unit", 18.0,  1,  2.5, false, 12, 2);
    add(104, ShipComponentType::MainDrive,         CompartmentId::Engineering, "Helion Main Drive",       32.0,  2, 16.0, true,  16, 3);
    add(105, ShipComponentType::ManeuveringRCS,    CompartmentId::Airlock,     "RCS Thruster Manifold",   12.0,  2,  3.5, false,  8, 1);
    add(106, ShipComponentType::ThermalRadiators,  CompartmentId::CargoBay,    "Amber Radiator Array",     6.0,  2,  0.0, false, 10, 2);
    add(107, ShipComponentType::Sensors,           CompartmentId::Cockpit,     "Cartographic Lidar",       9.0,  3,  2.0, false,  6, 1);
    add(108, ShipComponentType::ShieldGenerator,   CompartmentId::Engineering, "Deflector Field Coil",    20.0,  4,  8.0, true,  14, 3);
    add(109, ShipComponentType::WeaponArray,       CompartmentId::Cockpit,     "Orbital Defense Turret",  15.0,  5,  7.0, true,  12, 2);
    add(110, ShipComponentType::HullPlating,       CompartmentId::Airlock,     "Ceramic Hull Frame",       0.0,  1,  0.0, false, 18, 2);

    RecomputePowerAllocation();
    RecomputeHealthMetrics();
}

ShipComponent* ShipSystemsManager::FindComponent(ComponentID id)
{
    for (auto& c : components_)
    {
        if (c.id == id) return &c;
    }
    return nullptr;
}

const ShipComponent* ShipSystemsManager::FindComponent(ComponentID id) const
{
    for (const auto& c : components_)
    {
        if (c.id == id) return &c;
    }
    return nullptr;
}

ShipComponent* ShipSystemsManager::FindByType(ShipComponentType type)
{
    for (auto& c : components_)
    {
        if (c.type == type) return &c;
    }
    return nullptr;
}

const ShipComponent* ShipSystemsManager::FindByType(ShipComponentType type) const
{
    for (const auto& c : components_)
    {
        if (c.type == type) return &c;
    }
    return nullptr;
}

DamageState ShipSystemsManager::ComputeDamageState(double health, bool isolated, bool powered)
{
    if (health <= 0.001) return DamageState::Destroyed;
    if (isolated || !powered) return DamageState::Offline;
    if (health < 0.35) return DamageState::Critical;
    if (health < 0.80) return DamageState::Degraded;
    return DamageState::Nominal;
}

void ShipSystemsManager::RecomputePowerAllocation()
{
    const ShipComponent* reactor = FindByType(ShipComponentType::Reactor);
    const ShipComponent* bus = FindByType(ShipComponentType::PowerDistribution);

    const double reactorFactor = (reactor && !reactor->bIsolated) ? reactor->health : 0.0;
    const double busFactor = (bus && !bus->bIsolated) ? (0.35 + 0.65 * bus->health) : 0.0;

    telemetry_.reactorMaxOutputKw = baseReactorOutputKw_;
    telemetry_.availablePowerKw = baseReactorOutputKw_ * reactorFactor * busFactor;

    // Sort indices by priority ascending (1 = highest priority), deterministic tie-break by ID.
    std::vector<size_t> order;
    order.reserve(components_.size());
    for (size_t i = 0; i < components_.size(); ++i)
    {
        order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        if (components_[a].priority != components_[b].priority)
        {
            return components_[a].priority < components_[b].priority;
        }
        return components_[a].id.value < components_[b].id.value;
    });

    double remaining = telemetry_.availablePowerKw;
    double demand = 0.0;
    double allocated = 0.0;

    for (size_t idx : order)
    {
        ShipComponent& c = components_[idx];
        if (c.powerDrawKw <= 0.0)
        {
            c.allocatedPowerKw = 0.0;
            c.bPowered = (!c.bIsolated && c.health > 0.001);
            c.damageState = ComputeDamageState(c.health, c.bIsolated, c.bPowered);
            continue;
        }

        if (c.bIsolated || c.health <= 0.001)
        {
            c.allocatedPowerKw = 0.0;
            c.bPowered = false;
            c.damageState = ComputeDamageState(c.health, c.bIsolated, false);
            continue;
        }

        demand += c.powerDrawKw;
        if (remaining >= c.powerDrawKw)
        {
            c.allocatedPowerKw = c.powerDrawKw;
            remaining -= c.powerDrawKw;
            allocated += c.powerDrawKw;
            c.bPowered = true;
        }
        else if (remaining >= c.powerDrawKw * 0.4)
        {
            // Partial brownout support when at least 40% draw is available.
            c.allocatedPowerKw = remaining;
            allocated += remaining;
            remaining = 0.0;
            c.bPowered = true;
        }
        else
        {
            // Priority shedding: cut power so critical higher-priority systems remain online.
            c.allocatedPowerKw = 0.0;
            c.bPowered = false;
        }
        c.damageState = ComputeDamageState(c.health, c.bIsolated, c.bPowered);
    }

    telemetry_.totalPowerDemandKw = demand;
    telemetry_.totalPowerAllocatedKw = allocated;
    telemetry_.bBrownoutActive = (demand > telemetry_.availablePowerKw + 1e-4);
}

void ShipSystemsManager::RecomputeHealthMetrics()
{
    const ShipComponent* hull = FindByType(ShipComponentType::HullPlating);
    telemetry_.hullIntegrity = hull ? Clamp(hull->health, 0.0, 1.0) : 0.0;
}

void ShipSystemsManager::Update(double dtSeconds, double externalPropulsionHeatWatts)
{
    if (dtSeconds <= 0.0)
    {
        return;
    }

    RecomputePowerAllocation();

    // Thermal balance: heat input from active components + propulsion vs radiator rejection.
    double totalHeatKw = std::max(0.0, externalPropulsionHeatWatts / 1000.0);
    for (const auto& c : components_)
    {
        if (c.bPowered && !c.bIsolated && c.health > 0.001)
        {
            const double loadRatio = (c.powerDrawKw > 0.0) ? (c.allocatedPowerKw / c.powerDrawKw) : c.health;
            totalHeatKw += c.heatGenKw * loadRatio;
        }
    }

    const ShipComponent* rad = FindByType(ShipComponentType::ThermalRadiators);
    const double radEff = (rad && rad->bPowered && !rad->bIsolated) ? rad->health : 0.12; // Passive hull emission floor.

    // Stefan-Boltzmann-inspired radiative rejection scaled around 300 K baseline.
    const double tNorm = std::max(0.1, telemetry_.hullTemperatureK / 300.0);
    const double radiatedKw = radEff * 58.0 * (tNorm * tNorm * tNorm * tNorm - 0.15);
    const double thermalMassKjPerK = 48.0; // Compact cutter heat capacity tuned for responsive gameplay.
    const double dTempK = ((totalHeatKw - radiatedKw) * dtSeconds) / thermalMassKjPerK;
    telemetry_.hullTemperatureK = std::max(telemetry_.ambientSpaceTempK, telemetry_.hullTemperatureK + dTempK);
    telemetry_.bOverheatWarning = telemetry_.hullTemperatureK >= telemetry_.overheatThresholdK;

    // Sustained critical overheating degrades exposed electronics/engineering hardware.
    if (telemetry_.hullTemperatureK >= telemetry_.criticalOverheatK)
    {
        const double thermalDamage = 0.015 * dtSeconds;
        for (auto& c : components_)
        {
            if (c.type == ShipComponentType::MainDrive || c.type == ShipComponentType::PowerDistribution)
            {
                c.health = Clamp(c.health - thermalDamage, 0.0, 1.0);
                c.damageState = ComputeDamageState(c.health, c.bIsolated, c.bPowered);
            }
        }
    }

    // Life support / Oxygen reserves.
    const ShipComponent* life = FindByType(ShipComponentType::LifeSupport);
    if (life && life->bPowered && !life->bIsolated && life->health > 0.15)
    {
        const double refill = 0.025 * life->health * (life->allocatedPowerKw / std::max(1.0, life->powerDrawKw));
        telemetry_.oxygenLevel = Clamp(telemetry_.oxygenLevel + refill * dtSeconds, 0.0, 1.0);
    }
    else
    {
        telemetry_.oxygenLevel = Clamp(telemetry_.oxygenLevel - 0.012 * dtSeconds, 0.0, 1.0);
    }
    telemetry_.bOxygenWarning = (telemetry_.oxygenLevel < 0.30);

    // Shield charge responds directly to ShieldGenerator condition & power allocation.
    const double regen = GetShieldRegenRate();
    if (regen > 0.0)
    {
        telemetry_.shieldCharge = Clamp(telemetry_.shieldCharge + regen * dtSeconds, 0.0, 1.0);
    }
    else
    {
        telemetry_.shieldCharge = Clamp(telemetry_.shieldCharge - 0.03 * dtSeconds, 0.0, 1.0);
    }

    RecomputeHealthMetrics();
}

bool ShipSystemsManager::ApplyDamage(ComponentID id, double damageAmount)
{
    ShipComponent* c = FindComponent(id);
    if (!c || damageAmount <= 0.0)
    {
        return false;
    }
    c->health = Clamp(c->health - damageAmount, 0.0, 1.0);
    c->bDiagnosed = false;
    RecomputePowerAllocation();
    RecomputeHealthMetrics();
    return true;
}

bool ShipSystemsManager::DiagnoseComponent(ComponentID id)
{
    ShipComponent* c = FindComponent(id);
    if (!c) return false;
    c->bDiagnosed = true;
    return true;
}

bool ShipSystemsManager::IsolateComponent(ComponentID id, bool isolated)
{
    ShipComponent* c = FindComponent(id);
    if (!c) return false;
    c->bIsolated = isolated;
    RecomputePowerAllocation();
    return true;
}

bool ShipSystemsManager::SetPriority(ComponentID id, int32_t newPriority)
{
    ShipComponent* c = FindComponent(id);
    if (!c) return false;
    c->priority = std::clamp(newPriority, 1, 5);
    RecomputePowerAllocation();
    return true;
}

bool ShipSystemsManager::RepairComponent(ComponentID id, int32_t& ioAvailableParts, double repairAmount)
{
    ShipComponent* c = FindComponent(id);
    if (!c || repairAmount <= 0.0 || c->health >= 0.9999)
    {
        return false;
    }
    // Enforce physical safety workflow on high-voltage/reactor systems.
    if (c->bRequiresIsolationForRepair && !c->bIsolated)
    {
        return false;
    }

    const double neededDelta = std::min(repairAmount, 1.0 - c->health);
    const int32_t partCost = std::max(1, static_cast<int32_t>(std::ceil(neededDelta * static_cast<double>(c->repairCostPartsPerFull))));
    if (ioAvailableParts < partCost)
    {
        return false;
    }

    ioAvailableParts -= partCost;
    c->health = Clamp(c->health + neededDelta, 0.0, 1.0);
    RecomputePowerAllocation();
    RecomputeHealthMetrics();
    return true;
}

double ShipSystemsManager::GetMainDriveEfficiency() const
{
    const ShipComponent* drive = FindByType(ShipComponentType::MainDrive);
    if (!drive || drive->bIsolated || !drive->bPowered || drive->health <= 0.001) return 0.0;
    const double pRatio = drive->allocatedPowerKw / std::max(1.0, drive->powerDrawKw);
    return Clamp(drive->health * pRatio, 0.0, 1.0);
}

double ShipSystemsManager::GetRCSEfficiency() const
{
    const ShipComponent* rcs = FindByType(ShipComponentType::ManeuveringRCS);
    if (!rcs || rcs->bIsolated || !rcs->bPowered || rcs->health <= 0.001) return 0.0;
    const double pRatio = rcs->allocatedPowerKw / std::max(1.0, rcs->powerDrawKw);
    return Clamp(rcs->health * pRatio, 0.0, 1.0);
}

double ShipSystemsManager::GetSensorRangeMultiplier() const
{
    const ShipComponent* sensors = FindByType(ShipComponentType::Sensors);
    if (!sensors || sensors->bIsolated || !sensors->bPowered || sensors->health <= 0.001) return 0.15; // Passive cockpit backup.
    const double pRatio = sensors->allocatedPowerKw / std::max(1.0, sensors->powerDrawKw);
    return Clamp(0.15 + 0.85 * sensors->health * pRatio, 0.15, 1.0);
}

double ShipSystemsManager::GetShieldRegenRate() const
{
    const ShipComponent* shields = FindByType(ShipComponentType::ShieldGenerator);
    if (!shields || shields->bIsolated || !shields->bPowered || shields->health <= 0.001) return 0.0;
    const double pRatio = shields->allocatedPowerKw / std::max(1.0, shields->powerDrawKw);
    return 0.08 * shields->health * pRatio;
}

double ShipSystemsManager::GetHullIntegrity() const
{
    return telemetry_.hullIntegrity;
}

} // namespace SpacewarCore
