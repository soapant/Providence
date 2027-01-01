# Quests

Quests are data-driven and defined in `src/quests/*.c` with the `quest(...)` and `QUEST_CHAPTER(...)` macros. Each quest has tasks (requirements to meet) and rewards (items granted on claim).

## Opening the quest book

- Right-click the **Quest Book** item in your inventory.
- Or press the `` ` `` key (the `world.quests` input action).

The quest screen has a chapter list on the left, a dependency graph on the canvas, and a detail panel for the selected quest.

## Quest string format

```c
quest("oak_log | Log | icon:Oak Log | pos:0,2 | tasks: have 2 Oak Log | rewards: 16 Oak Log | desc: Punch a tree.");
```

Segments are split on `|`. The first two segments are `id` and `name`. Remaining segments are fields:

- `icon:<item>` - icon item (defaults to the first task's item).
- `dep:<id>[,<id>...]` - quest ids that must be completed before this quest unlocks.
- `tier:<tier>` / `sci:<tier>` - raise the quest's minimum tech tier (default is the chapter's tier).
- `pos:<x>,<y>` - explicit graph node position (default is an automatic dependency layout).
- `scale:<n>` - graph node icon size scale (default 1).
- `repeatable[:<seconds>]` - the quest can be completed again after claiming; cooldown defaults to 1s.
- `cooldown:<seconds>` - sets the repeat cooldown for repeatable quests.
- `tasks:...` - task list (see below).
- `rewards:...` - reward list (see below).
- `desc:<text>` - description shown in the detail panel.

Limits: id at most 32 chars, name 64, desc 1024; at most 8 tasks, 8 rewards, 8 deps. Unknown fields or unknown item names are reported on stderr.

## Tasks

Tasks are separated by `;`. Each task is one of:

- `check` (or `checkbox`) - a manual checkbox; click it in the quest screen detail panel.
- `have <count> <item>` - the main inventory must hold at least `<count>` of the item (e.g. `have 2 Oak Log`).
- `have <count> tag:<tag>` or `have <count> #<tag>` - at least `<count>` items carrying the tag (e.g. `have 1 tag:tool:hammer`).
- `consume <count> <item>` or `consume <count> tag:<tag>` - like `have`, but the required items are only taken when you press Submit (see below).

Examples from the shipped quests:

```c
quest("oak_log | Log | icon:Oak Log | tasks: have 2 Oak Log | rewards: 16 Oak Log |");
quest("hammer | Hammer | icon:Copper Hammer | dep:ore_veins | tasks: have 1 tag:tool:hammer | rewards: 4 Copper Ingot |");
quest("intr | Introduction | icon:Oak Log | tasks: check | rewards: 1 ULV Mystery Box |");
quest("planks | Planks and Sticks | icon:Oak Planks | dep:oak_log | tasks: have 8 Oak Planks; have 4 Stick | rewards: 16 Oak Planks |");
quest("ore_veins | Ore Veins | icon:Copper Ingot | tasks: have 1 Copper Ingot; have 1 Tin Ingot; have 1 Lead Ingot | rewards: 8 Copper Ingot; 4 Tin Ingot; 4 Lead Ingot |");
```

## Unlocking

A quest is unlocked when:

- its chapter is visible: chapter min tier <= current tech tier;
- the quest's min tier (chapter default, or `tier:`/`sci:`) <= current tech tier;
- every quest in its `dep:` list is completed.

## Completing a quest

`have` tasks are checked every frame against your main inventory; `check` tasks must be ticked manually.

- Quests without `consume` tasks complete automatically once all tasks pass; a toast appears.
- Quests with any `consume` task never auto-complete: once the other tasks pass, press **Submit** in the quest detail panel; the required items are consumed and the quest completes.

Checkbox tasks are ticked manually by clicking the checkbox in the quest screen detail panel; once the last task passes, the quest completes automatically.

## Rewards and claiming

Rewards are granted by pressing **Claim** after a quest is completed (and not yet claimed). For `choice` rewards, pick one option in the detail panel; options are written as `choice <count> <item>[, <count> <item>...]`.

- Multiple item rewards are separated by `;` in the `rewards:` segment (e.g. `rewards: 8 Copper Ingot; 4 Tin Ingot`).
- `repeatable` quests reset after claiming: the task checkboxes are cleared, the quest can be completed again, and claim is available again after the cooldown (`repeatable:600s` in the optional chapter).

## Where quests live

- `src/quests/start.c` - Introduction, controls, item list, mouse, recipe view, nearby storage, chains, ideology.
- `src/quests/ulv.c` - ULV progression chain (logs -> planks -> stone age -> ore veins -> tools -> circuits).
- `src/quests/optional.c` - repeatable quests for ore veins/gas nodes.
