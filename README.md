# Providence

A solo, hardcoded, no-mod **voxel automation game** built around one merged recipe economy: realistic recipes from **GregTech New Horizons (GTNH)** and **Pyanodons**, with **GTNH-style energy** and a custom **Providence** output-multiplication system on top.

> **Status: early development.** There are no releases yet, and the game currently has only a couple of recipes. Almost everything below is the **design plan**, not what exists today. Expect it to change.

Works on **Linux and Windows**.

## About this project

Providence is a **side project**. My main project is [Skald](https://github.com/soapant/Skald), which has stricter rules and much cleaner code. Providence is where I build fast and experiment with a game I want to play.

- **Built quickly, with AI assistance.** I read and understand the code the AI produces and don't merge things blindly, but I'm not strict about it.
- **The code is early and rough.** Expect messy parts and half-finished systems. See [CONTRIBUTING.md](CONTRIBUTING.md) for the conventions the code is moving toward.

## Building

Providence builds with [nob](https://github.com/tsoding/nob.h), a build tool written in C. You only need a C compiler (`gcc`).

```sh
# 1. Bootstrap the build tool (once)
gcc -o nob nob.c

# 2. Build
./nob

# 3. Build and run
./nob -run
```

## Vision

- **Automation is the entire game.** You design and feed machines; you never operate them.
- **A merged, realistic recipe graph.** Pyanodons provides real-life chemistry, metallurgy and biology, with byproducts and feedback loops. GTNH provides machine structure, energy and scale.
- **Simplicity over vanilla tax.** Nothing from vanilla Minecraft is kept unless it informs a build decision.
- **Clear progression.** Recipes are hidden until researched, so you always know exactly what you can make now.

## What's removed (on purpose)

- **Vanilla survival complexity:** hunger, health, day/night, mob-combat gating, water flow physics, per-block-type breaking (a shovel breaks a diamond block), manual crafting burden and chunk-loading.
- **Adventuring:** no survival, combat or loot layer. Development time goes into automation.
- **Modding:** the game is hardcoded, with no mod support.

## Planned design

### Energy and Providence

Energy follows GTNH voltage tiers. On top of that sits **Providence**, a separate layer unlocked after UV. Upper machines are Providence variants (e.g. "Providence Assembler").

- A ladder of ingots, **Providence-1, 2, 3…**. Providence-k requires Providence-(k-1), era materials and science.
- **Every recipe** is affected, including ones not yet unlocked.
- **Providence-k multiplies output by k and divides input by k.** A fractional carry keeps long-run averages exact.

```
effective_time = base_time / (machine_speed * overclock * providence_speed)
output         = base_output * providence_out
input          = base_input  / providence_in
```

Speed and yield are independent.

### Logistics

One transport abstraction (a graph of endpoints and edges) is used twice, with one IO contract per machine.

- **Early:** a single dumb universal conduit for items, fluids and energy. It auto-pushes and pulls between chests and tanks, with no filters. Cheap, and it replaces belts.
- **Late:** an AE2-style smart layer on the same graph, with filters, priority, cells, patterns, autocrafting, requests, fluid routing and scale.

### Science and tech

A merged Factorio and GTNH model with **one science pack per era** as currency: steam, electricity, MV, HV, EV, IV, LuV, ZPM, UV, Providence. Complex chemistry is kept.

- **Three gates, all required:** tech unlocked, voltage tier reached, and Providence level.
- **Hidden until unlocked:** locked recipes aren't shown.
- Science packs are automated recipes in the merged graph.
- Science purchases Providence tiers (plus materials and the previous ingot), and Providence scales science production in turn.

### Ores and materials

One ore per metal. The canonical chain is:

`ore → crushed/dust → [wash] → dust → ingot`, plus `molten → cast` and byproducts.

It escalates in three tiers:

| Tier | Processing |
|---|---|
| **0: Manual** | Poor smelt ratio, no byproducts. |
| **Steam** | First crushing machine, better yield, first byproduct. Fluids start here. |
| **Electric** | Crush, wash, purify, with recovery, molten metal, casting, additives and a probabilistic bonus. |

Escalation means better yield, fewer steps, more recovery and casting, not more variants. Each tier is strictly better than the last, and Providence ×k applies on top.

## Roadmap

1. **Backbone:** world and block simplicity, machine runtime, energy, transport, recipe schema.
2. **Recipe pipeline:** merge the GTNH and Pyanodons recipe sets.
3. **Progression layer:** voltage tiers, then one science pack and tech nodes per era, then the Providence ingot chain, then Providence machine variants.

## Contributing

Pull requests are welcome. Please read [CONTRIBUTING.md](CONTRIBUTING.md) first so you know what the game is going for.

## License

MPL-2.0. See [LICENSE](LICENSE). Some assets are from [Weft](https://github.com/Weft-Rust/Weft); see [NOTICE.md](NOTICE.md).
