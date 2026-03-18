# Domain: Vehicle — Vehicle Simulation Tags [NEW]

> **Status:** PLANNED — Critical gap. No header file yet.
> **Proposed header:** `UWVehicleTags.h` (~45 tags)
>
> Needed for: racing games, space sims, naval games, vehicular combat.

---

## Vehicle.Type
```
UW.Vehicle.Type
  Ground | Wheeled | Tracked | Hover | Boat | Submarine | Aircraft | Helicopter
  Spacecraft | Mech | Bicycle | Mount | Rail
```

## Vehicle.State
```
UW.Vehicle.State
  Idle | Accelerating | Cruising | Braking | Reversing | Drifting | Boosting
  Stalled | Damaged | Sinking | Airborne | Submerged | Docked | Parked | Towing
```

## Vehicle.Subsystem
```
UW.Vehicle.Subsystem
  Engine | Steering | Brakes | Fuel | Armor | Weapons | Shields | Radar
  Communications | LifeSupport | Cargo | Turret | Landing | Thruster
```

## Vehicle.Fuel
```
UW.Vehicle.Fuel
  Gasoline | Diesel | Electric | Nuclear | Magic | Solar | Steam | Hydrogen | Infinite
```

## Vehicle.Seat
```
UW.Vehicle.Seat
  Driver | Gunner | Passenger | Commander | Engineer | CoPilot
```

---

## Cross-References

| Related Domain | Tags |
|---------------|------|
| Signal | `Signal.Vehicle.*` (Entered, Exited, Destroyed, etc.) |
| Action | `Action.Vehicle.*` (Drive, Steer, Accelerate, etc.) |
| Taxonomy | `Taxonomy.Category.Vehicle.*` (Cart, Boat, Ship, etc.) |
| Preset | `Preset.Vehicle.*` (Cart, Boat, Horse, etc.) |
| Affordance | `Affordance.Vehicle.*` (DriveIn, RideOn, etc.) |
| Navigation | `Nav.Link.VehicleRamp`, `Nav.Link.DockingPoint`, etc. |
