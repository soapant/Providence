# Providence

A solo, hardcoded, no-mod **voxel automation game** built around one merged recipe economy: realistic recipes from **GregTech New Horizons (GTNH)** + **Pyanodons**, restructured for simplicity, with **GTNH-style energy** and a custom **Providence** output-multiplication system on top.

---

## What it's going for

- **Automation is the entire game.** You design and feed machines; you never operate them. All-in automation.
- **A merged, realistic recipe graph.** Pyanodons supplies literal-real-life chemistry/metallurgy/biology + byproducts + feedback loops; GTNH supplies machine structure, energy, and scale.
- **Simplicity over vanilla tax.** Nothing in vanilla Minecraft that doesn't inform a build decision is kept.
- **Clear progression.** Hidden-until-researched recipes; always know exactly what you can make now.

## What's removed (on purpose)
- Vanilla Minecraft complexity: hunger/health survival, day/night, mob-combat gating, **water flow physics**, **per-block-type breaking**, manual crafting burden, chunk-loading, etc. A shovel breaks a diamond block. No block-type separation.
- **No adventuring.** No survival/combat/loot layer; no GTNH-style adventure; nothing optional you won't do. (Development time is spent on automation.)
- **No mod support / no modding.**.

### Energy (GTNH voltage + Providence)
- **Providence** (orthogonal layer, post-UV; upper machines are "Providence Assembler", etc.):
  - Ladder of ingots **Providence-1, 2, 3…**; Providence-k requires **Providence-(k-1) + era materials** + **science**.
  - **Every recipe** is affected, **including ones not yet unlocked**.
  - **Providence-k: output ×k AND input ÷k**; fractional carry keeps long-run averages exact. (Baseline k=1 + 50%-extra example.)
- `effective_time = base_time ÷ (machine_speed × overclock × providence_speed)`; `output = base_output × providence_out`; `input = base_input ÷ providence_in`. Speed ⊥ yield.

### Logistics (no belts)
- **One transport abstraction** (graph of endpoints + edges), used twice.
- **Early:** one **dumb universal conduit** (items + fluids + energy), auto-push/pull, chests/tanks, no filters. Cheap; replaces belts.
- **Late:** **AE2-style smart layer** on the same graph — filters, priority, cells, patterns, **autocrafting**, requests, fluid routing, scale.**
- One IO contract per machine.

### Science / tech (merged Factorio + GTNH)
- **One science pack per era** as currency (steam-science, electricity-science, MV, HV, EV, IV, LuV, ZPM, UV, providence…); complex chemistry kept.
- **Three gates, all required:** science/tech unlocked + voltage tier + Providence. **Hidden-until-unlocked** display.
- **Science packs are automated recipes** in the merged graph; **science purchases Providence tiers** (+ materials + previous ingot); providence scales science production too.

### Ore / materials
- One ore per metal; **no vanilla tax**.
- **Canonical chain:** `ore → crushed/dust → [wash] → dust → ingot`, `molten → cast`, byproducts; escalated in **3 tiers.
  - **Tier 0 manual:** poor smelt ratio; no byproducts.
  - **Steam:** first machine crushes; better yield; **first byproduct**; (fluids start here).
  - **Electric + realism:** crush → wash → purify; recovery; molten + casting + additives; probabilistic bonus.
- Escalation = **yield + fewer steps + recovery + casting**, not more variants; monotonic. Providence ×k on top. Realistic numbers chosen to match your hardcoded set.

## Planning / implementation order

1. **Backbone first:** world/block simplicity; machine runtime; energy; transport; recipe schema. 
2. **Recipe pipeline:** merge GTNH + Pyanodons → **dedupe to Pyanodons names** → unified schema → **speed-normalization linter** (nothing slow for stage; no tick accel) → **canonical chain** per output → drop probabilistic noise where it adds only tedium. 
3. **Progression layer:** voltage tiers → **one science pack/era + tech nodes** → **Providence ingot chain** → providenced machine variants. 
4. **No adventure, no mods, no TURDs, no mk-tiers, no belts.** 
## License
MPL-2.0. See LICENSE. Some assets are from Weft, see NOTICE.md.
