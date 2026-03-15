# Domain: Dialogue — Dialogue & Conversation Tags [NEW]

> **Status:** PLANNED — Critical gap. Only 3 `Signal.Quest.Dialog*` tags exist.
> **Proposed header:** `UWDialogueTags.h` (~40 tags)
>
> Needed for: NPC conversation trees, branching dialogue, persuasion mechanics.

---

## Dialogue.Type
```
UW.Dialogue.Type
  Greeting | Farewell | Quest | Trade | Lore | Gossip | Threat | Plea
  Interrogation | Persuasion | Negotiation | Confession | Tutorial | Bark | Monologue
```

## Dialogue.Skill
```
UW.Dialogue.Skill
  Persuade | Intimidate | Deceive | Charm | Bribe | Flatter | Reason | Empathize
  Provoke | Seduce | Bluff | Blackmail
```

## Dialogue.Response
```
UW.Dialogue.Response
  Agree | Refuse | Neutral | Hostile | Friendly | Sarcastic | Honest | Deceptive
  Evasive | Curious | Dismissive
```

## Dialogue.State
```
UW.Dialogue.State
  Available | InProgress | Exhausted | Locked | Branching | WaitingForResponse
```

## Dialogue.Mood
```
UW.Dialogue.Mood
  Formal | Casual | Urgent | Calm | Angry | Sad | Joyful | Fearful | Mysterious
```

---

## Cross-References

| Related Domain | Tags |
|---------------|------|
| Signal | `Signal.Dialogue.*` (DialogStarted, ChoiceMade, etc.) |
| AI | `AI.Emotion.*`, `AI.Disposition.*` |
| Social | `Social.Opinion.*`, `Social.Relationship.*` |
| Action | `Action.Social.*` (Talk, Persuade, etc.) |
| Need | `Need.Social.Communication` |
