# Domain: Persistence — Save & Persistence System

> Scope, priority, serialization strategy, and lifecycle of saved data.
>
> **Header:** `Public/Core/UWPersistenceTags.h` (~20 tags)

---

## Persistence.Scope
```
UW.Persistence.Scope
  Session | World | Player | Global | Temporary
```

## Persistence.Priority
```
UW.Persistence.Priority
  Critical | High | Normal | Low | NeverSave
```

## Persistence.Serialization
```
UW.Persistence.Serialization
  Full | Delta | Reference | Procedural | Transient
```

## Persistence.Lifecycle
```
UW.Persistence.Lifecycle
  Created | Modified | Deleted | Archived | Restored
```
