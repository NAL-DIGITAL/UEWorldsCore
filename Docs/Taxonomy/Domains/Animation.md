# Domain: Animation — Animation State Classification

> Montage types, transitions, IK targets, and animation layers.
>
> **Header:** `Public/Animation/UWAnimationTags.h` (~41 tags)

---

## Anim.Montage

### Attack
```
UW.Anim.Montage.Attack
  Light | Heavy | Combo | Special
```

### Hit
```
UW.Anim.Montage.Hit
  Light | Heavy | Knockback | Stagger
```

### Death
```
UW.Anim.Montage.Death
  Forward | Backward | Left | Right
```

### General
```
UW.Anim.Montage
  Interact | Emote | Ability | Reload | Equip | Unequip
```

## Anim.Transition
```
UW.Anim.Transition
  StartMoving | StopMoving | DirectionChange | SpeedChange | StanceChange
  Landing | Takeoff | MountEnter | MountExit
```

## Anim.IK
```
UW.Anim.IK
  FootPlacement | HandGrip | HeadLookAt | AimOffset | WallLean | LedgeGrab | ObjectHold
```

## Anim.Layer
```
UW.Anim.Layer
  Base | UpperBody | LowerBody | FullBody | Additive | Face | Hands
```
