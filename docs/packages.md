# Optional packages

Genre-specific systems live in separate workspace packages under `packages/` so games without them pay zero compile or runtime cost.

Add any package to the `deps` list in `package.blood`:

```text
deps: [
    Dep { name: "b2d", source: .Git { url: "https://github.com/bjarneo/b2d.git", tag: "v1.0.0" }, allow_ffi: true, caps: [] }
    Dep { name: "b2d_rpg", path: "../b2d/packages/b2d_rpg", caps: [] }
]
```

## `b2d_rpg`: inventory, items, crafting, and equipment

Located in `packages/b2d_rpg/`.

- `ItemCatalog` defines item IDs, names, stack limits, weights, equipment slots, stat bonuses, and values.
- `Inventory` manages slot-limited and weight-limited item stacks with `add`, `remove`, `count_of`, and `weight`.
- `Recipe`, `can_craft`, and `craft` verify and consume ingredients atomically.
- `Equipment` swaps gear across slots (`Weapon`, `Offhand`, `Head`, `Chest`, `Legs`, `Ring`, `Amulet`) and aggregates `total_stats`.

## `b2d_dialogue`: branching dialogue

Located in `packages/b2d_dialogue/`.

- `DialogueGraph` defines nodes and conditional choices (`FlagTrue`, `FlagFalse`, `VarAtLeast`, `VarBelow`, `VarEquals`).
- Choices execute side effects (`SetFlag`, `AddVar`, `SetVar`, `EmitEvent`) against `DialogueState`.
- `DialogueGraph.view(state, translations)` resolves speakers, body lines, and visible choices through `b2d.Translations`.

## `b2d_procgen`: procedural generation

Located in `packages/b2d_procgen/`.

- `generate_dungeon` carves non-overlapping rooms connected by L-shaped corridors.
- `generate_cave` builds organic cavern grids with cellular automata smoothing.
- `erode_thermal` and `erode_hydraulic` erode `b2d.Heights` terrain grids directly.
- `generate_world` builds multi-biome maps (`Ocean`, `Beach`, `Desert`, `Plains`, `Forest`, `Tundra`, `Mountain`, `SnowPeak`) from elevation, moisture, and temperature noise fields.
