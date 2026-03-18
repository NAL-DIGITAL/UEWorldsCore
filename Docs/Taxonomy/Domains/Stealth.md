# Domain: Stealth — Stealth & Infiltration Tags [NEW]

> **Status:** PLANNED — Critical gap. Only `State.Combat.Stealthed` exists.
> **Proposed header:** `UWStealthTags.h` (~30 tags)
>
> Needed for: stealth/infiltration games (Hitman, Dishonored, MGS style).

---

## Stealth.Visibility
```
UW.Stealth.Visibility
  Hidden | Obscured | Partial | Exposed | Silhouetted
```

## Stealth.Detection
```
UW.Stealth.Detection
  Undetected | Suspicious | Investigating | Detected | Identified | Lost
```

## Stealth.NoiseLevel
```
UW.Stealth.NoiseLevel
  Silent | Whisper | Quiet | Normal | Loud | Deafening
```

## Stealth.Cover
```
UW.Stealth.Cover
  FullCover | HalfCover | Concealment | Open | Shadow | Crowd
```

## Stealth.Disguise
```
UW.Stealth.Disguise
  None | Civilian | Guard | Officer | Custom | Blown
```

---

## Cross-References

| Related Domain | Tags |
|---------------|------|
| Signal | `Signal.Stealth.*` (DetectionChanged, AlertRaised, etc.) |
| Action | `Action.Stealth.*` (Hide, Sneak, Distract, etc.) |
| AI | `AI.AlertState.*` (Unaware, Suspicious, Alert, etc.) |
| Affordance | `Affordance.Stealth.*` (HideIn, CrawlThrough, etc.) |
| State | `State.Combat.Stealthed` |
| Property | `Property.Audio.Quiet`, `Property.Visual.Camouflaged` |
