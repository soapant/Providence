# Contributing to Providence

Pull requests are welcome. Providence is a solo project in **very early development**, so the most important thing is that you understand what the game is going for before you write code. Please read this whole page first, then the [README](README.md).

## Heads up: the code is rough
The codebase is early and changing fast. Expect messy parts, missing structure and half-finished systems. Don't take what you see as the standard to match; follow the conventions below instead. Cleanup and refactoring PRs that move code toward these conventions are welcome.

## What the project is trying to be
A **simple, highly automated voxel game** with a **single merged, realistic recipe economy** (GTNH + Pyanodons), **GTNH-style energy**, and a **Providence** output-multiplication layer. In short: **automation over tedium, realism where it creates decisions, and nothing optional that adds work.**

If a change doesn't fit that, it probably won't be merged, however well it's written. When in doubt, open an issue and ask before spending time on a PR.

## Design principles (non-negotiable)
1. **Simplicity wins.** Cut anything that doesn't inform a build decision.
2. **No vanilla-Minecraft tax.** No hunger or survival, no water-flow physics, no per-block-type breaking, no manual crafting burden, no tick acceleration, no chunk-loading games.
3. **No adventure or combat layer.** Development time goes to automation.
4. **No mod support.** There is no plugin or modding API.
5. **Realism from Pyanodons, structure from GTNH.** Keeping both in full just clutters the game.
6. **No AI-generated recipes.** Every recipe, byproduct, and progression step must be designed by a human. AI is bad at balancing factory loops and makes dull, broken chains—PRs with AI-authored recipe design will be rejected.

## Code conventions

The game is written in **C**.

- **PascalCase** for functions and identifiers.
- **Modular.** Split code into small, focused modules with clear responsibilities.
- **One machine per file.** Each machine lives in its own file.
- **No machine-specific logic in the engine.** Internals (the machine runtime, energy, transport, recipe handling) must stay generic. Don't add `if (machine == X)` special cases or hardcode details of one machine into shared code. Anything specific to a machine belongs in that machine's file.
- **Recipes are data, structure is code.** Keep recipes in the unified schema and don't special-case them inside machine logic.
- **Explicit over clever.** Prefer readable, hardcoded tables over general frameworks.
- **Match the surrounding style**, and keep PRs small and focused.

### Hardcoded content, generic engine

Content (the tech tree, items, machines, energy, Providence) is hardcoded, and there is no plugin architecture. The engine code that runs that content stays generic. Adding a machine should mean adding a file, not editing the internals (most of the time).
