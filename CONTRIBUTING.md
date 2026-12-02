# Contributing to Providence

## Current status

**Providence is a personal, solo, hardcoded project built primarily for the author to play.** It is **not open to external contributions yet**, has **no mod support**, and is **not yet published**. It *may* be open-sourced later; when it is, contribution terms will be added here.

For now, this document records the **project's direction and conventions** so the author (and anyone reading) stays consistent. Pull requests / issues are not being accepted at this time.

If the author later opens contributions, expect: small focused changes, no new complexity, matching existing style, tests/balance checks where applicable, and respect for the non-goals below.

## What the project is trying to be

A **simple, highly-automated voxel game** with a **single merged, realistic recipe economy** (GTNH + Pyanodons), **GTNH-style energy**, and a **Providence** output-multiplication layer. See `README.md` for the full pitch. In short: **one way per thing, automation over tedium, realism where it creates decisions, nothing optional that adds work.**

## Design principles (non-negotiable)

1. **Simplicity wins.** Cut anything that doesn't inform a build decision. 
2. **One canonical recipe per output per tier.** Realism in the *steps*, **not** GTNH's 20 parallel routes. 
3. **No vanilla-Minecraft tax.** No hunger/survival, no water-flow physics, no per-block-type breaking, no manual crafting burden, no tick acceleration, no chunk-loading games. 
4. **No adventure / no combat layer.** Development time goes to automation. 
5. **No mod support / no modding.** Everything hardcoded. 
6. **Nothing slow for its stage.** Normalize recipe time; per-stage speed floor; no tick-accel crutch. 
7. **Realism from Pyanodons + structure from GTNH**, not a mashup that keeps both clutters. 
8. **Reward investment.** Voltage + Providence improve what you already built; no pure grind. 

## Hardcoding decision

- **No plugin/mod architecture.** Recipes, tech tree, items, machines, energy, providence are hardcoded data + logic. 
- **Recipes are data, structure is code.** Keep recipes in the unified schema; don't special-case inside machine logic. 
- **Backbone first, progression second.** Stabilize world/energy/transport/recipe schema before building the progression tree. 
- **Solo-friendly.** Favor explicit, readable hardcoded tables over general frameworks. 

## What won't be accepted (even if contributions open later)

- Anything re-introducing removed complexity (belts, mk-tiers, TURDs, adventure, survival, water-flow, block-type breaking, tick-accel reliance, vanilla crafting tedium). 
- **New parallel recipe routes** for something that already has a canonical chain. 
- **Mod/plugin APIs.** 
- **Per-subprocess science currencies** (era packs + tech nodes only). 
- **Slow recipes** that rely on acceleration. 

## Conventions

- **Naming:** **Pyanodons-style names**, **deduped**; one name per item. Map GTNH equivalents onto it. 
- **Recipe schema:** unified `inputs`/`outputs`/`fluids`/`probability`/`time`/`requiredTech`/`requiredTier`. 
- **Tiered escalation** must be **monotonic** (poor → better each tier; yield + fewer steps + recovery + casting). 
- **Logistics:** one transport abstraction; dumb conduits early, AE2-style smart layer late; no belts. 
- **Fluids early**; not gated behind AE2; no plumbing physics. 
- **Recipes validated** by a speed-normalization + canonical-chain linter before shipping. 

## Recipe data provenance

Merged source data in `Data/gtnh/` + `Data/pyanodons/` extracted verbatim from GTNH 2.9.2 (`2.9.2-v7-r07a69d535c26`, sha256-verified format-7 pack) and FactorioLab `pysalf` v12 (Pyanodons). These are **inputs to the merge**, not the final hardcoded recipes; dedupe + rename + re-time + canonicalize happen in the recipe pipeline. Don't edit extracted source dumps in place; re-run extraction. 

## Open questions (not yet locked)

- Providence speed ÷k; energy-cost knob; providence↔voltage pairing. 
- Exact ore ratios per metal. 
- Science-pack list + providence-node costs. 

Track decisions in `README.md` as they're finalized.
