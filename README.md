# Providence

A solo, hardcoded, no-mod **voxel automation game** built around one merged recipe economy: realistic recipes from **GregTech New Horizons (GTNH)** and **Pyanodons**, with **GTNH-style energy** and a custom **Providence** output-multiplication system on top.

> **Status: early playable prototype.** Progression currently runs roughly from ULV through MV; quests, UI polish, and upper tiers are still being built out.

Works on **Linux and Windows**.

![Ragged ULV factory base with conduits and machines](docs/screenshots/1.png)

## About this project

Providence is a side project alongside [Skald](https://github.com/soapant/Skald), used to test heavy automation mechanics in a native C voxel engine.

- **AI-assisted code, human-designed recipes:** LLMs are used to draft boilerplate and speed up C development, but every line is reviewed and tested directly. **Recipes and progression balance are strictly human-designed**—no AI-generated recipe chains.
- **Rough edges expected:** Expect unfinished UI, placeholder assets, and breaking changes while the progression spine settles. See [CONTRIBUTING.md](CONTRIBUTING.md) for current conventions.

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

- **Automation is the entire game.** You design and feed machines.
- **A merged, realistic recipe graph.** Pyanodons provides real-life chemistry, metallurgy and biology, with byproducts and feedback loops. GTNH provides machine structure, energy and scale.
- **Simplicity over vanilla tax.** Nothing from vanilla Minecraft is kept unless it informs a build decision.
- **Clear progression.** Recipes are hidden until researched, so you always know exactly what you can make now.

## What's removed (on purpose)
- **Vanilla survival complexity:** hunger, health, day/night, mob-combat gating, water flow physics, per-block-type breaking , manual crafting burden and chunk-loading.
- **Adventuring:** no survival, combat or loot layer. Development time goes into automation.
- **Modding:** the game is hardcoded, with no mod support.

## Screenshots

| Automation & UI | What it shows |
|---|---|
| ![ULV starter chain](docs/screenshots/2.png) | Early ULV chain with machines, conduits, and cables |
| ![Recipe viewer](docs/screenshots/3.png) | LV Science recipe, bookmarks, and tiered item list |
| ![Production screen](docs/screenshots/4.png) | Production and consumption overview |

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

### Logistics

One transport abstraction (a graph of endpoints and edges) is used twice, with one IO contract per machine.

- **Early:** a single dumb universal conduit for items, fluids and energy. It auto-pushes and pulls between chests and tanks, with no filters. Cheap.
- **Late:** an AE2-style smart layer on the same graph, with filters, priority, cells, patterns, autocrafting, requests, fluid routing and scale.

### Science and tech
A merged Factorio and GTNH model with **one science pack per era** as currency: ULV,LV, MV, HV, EV, IV, LuV, ZPM, UV, Providence. Complex chemistry is kept.

- **Three gates, all required:** tech unlocked, voltage tier reached, and Providence level.
- Science packs are automated recipes in the merged graph.

## Roadmap
1. **Backbone:** world and block simplicity, machine runtime, energy, transport, recipe schema.
2. **Recipe pipeline:** merge the GTNH and Pyanodons recipe sets plus more recipes unique to Providence.
3. **Progression layer:** voltage tiers, then one science pack per era, then the Providence ingot chain, then Providence machine variants.

## Contributing
Pull requests are welcome. Please read [CONTRIBUTING.md](CONTRIBUTING.md) first so you know what the game is going for.

## Docs
- [Recipe authoring](docs/recipes.md)

## License
MPL-2.0. See [LICENSE](LICENSE). Some assets are from [Weft](https://github.com/Weft-Rust/Weft); see [NOTICE.md](NOTICE.md).
