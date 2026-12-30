# Audio Design Document

**Status:** Direction Defined (MetaSounds Plugin Enabled in `.uproject`; Implementation Planned Phase 7)

## Hard-Vacuum Audio Rule
Ordinary atmospheric sound does **not** propagate through space outside the ship. All audible cues come from physically motivated sources:
1. **Hull-Conducted Vibration:** Low-frequency rumble from `Helion Main Drive`, RCS valve thumps, micro-meteorite impacts, and weapons fire transmitted into the ship frame.
2. **Interior Ship Soundscape:** Air circulation hum (drops smoothly when `LifeSupport` loses power), relay clicks, electrical coil whine, pressurized door hydraulics, footsteps on deck grating, and cockpit caution chimes.
3. **Toggleable Acoustic Sensor Synthesis (Sonification):** When enabled on the Flight Deck, external telemetry (nearby pulsar beats, Resonance Shear anomalies, incoming projectiles) is clearly presented as synthetic cockpit audio that can be muted or degraded if `Sensors` is damaged.

## MetaSounds Integration Plan
Use UE 5.9 MetaSounds graphs driven by `USpacewarShipSystemsComponent` and `USpacewarFlightComponent` parameters (thrust fraction, hull Kelvin, oxygen level, brownout flag).
