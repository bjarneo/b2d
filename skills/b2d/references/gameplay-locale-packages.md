# Localization, accessibility, AI, ECS, animation, and optional packages

## Localization, text shaping, IME, and accessibility

- `b2d.Translations` loads `key = value` tables (`load_text`), follows `active -> primary -> fallback` lookup, formats `{0}` arguments (`t_args`), and selects CLDR cardinal plurals (`t_plural`, `plural_form`). Call `tr.use_game_locale(g)` to follow the player's OS locale.
- `b2d.shape_arabic` applies contextual Arabic letter forms and Lam-Alef ligatures. `b2d.reorder_bidi_visual` orders mixed LTR and RTL runs visually. `b2d.rtl_align` and `b2d.rtl_x` mirror UI layout.
- `b2d.grapheme_clusters` and `g.text_in_shaped` keep combining diacritics, Indic virama conjuncts, and ZWJ emoji intact across line breaks.
- Read live OS IME composition state with `g.ime_text()`, `g.ime_cursor()`, `g.ime_selection()`, `g.ime_active()`, and position the candidate window with `g.set_ime_rect(x, y, w, h)`.
- Configure player accessibility with `b2d.Accessibility`, `g.apply_accessibility(a)`, `a.effective_shake()`, `b2d.accessible_color(c, mode)`, and `b2d.CaptionQueue`.

## Optional ECS, pools, and transform hierarchy

- `b2d.EntityRegistry` allocates generational `EntityId` handles.
- `b2d.ComponentStore<T>` provides O(1) sparse-set component storage with `query2` and `query3` intersection queries.
- `b2d.ObjectPool<T>` recycles pooled slots with generational `PoolHandle`s.
- `b2d.TransformTree` propagates parent-child `Place3` hierarchies with cycle protection (`add`, `set_parent`, `set_local`, `update_world`, `world`).

## Game AI and navigation

- `b2d.Fsm` tracks finite state transitions and time in state.
- `b2d.BehaviorTree` and `b2d.Blackboard` evaluate `Sequence`, `Selector`, `Invert`, condition, and action nodes cleanly inside the game loop.
- `b2d.Perception` and `b2d.SenseConfig` compute vision cones, sound hearing, awareness gain and decay, and last-known target memory.
- `b2d.steer_seek`, `steer_flee`, `steer_arrive`, `steer_avoid`, and `b2d.Crowd` handle local obstacle avoidance and multi-agent reciprocal crowd separation.
- `b2d.NavBuild` supports `agent_radius` and `agent_height` clearance filtering. `NavMesh.add_offmesh_link` connects jumps, ladders, drops, doors, and teleports directly in A* pathfinding.

## Animation state machines, 3D events, and cutscenes

- `b2d.AnimMachine` and `b2d.AnimLayer` evaluate typed transition conditions, cross-fade clips, and blend bone-masked layers onto a 3D `Stance` (`apply`).
- `b2d.AnimEventTrack` polls timed 3D animation clip events across loop boundaries.
- `b2d.Timeline` coordinates keyframed 3D cameras, animation cues, sound cues, and scripted events for cutscenes.

## Optional packages

Add any optional workspace package under `packages/` to `package.blood` when your game needs genre-specific systems:

- **`b2d_rpg`** (`packages/b2d_rpg`): `ItemCatalog`, stackable weight-limited `Inventory`, `Recipe` and `craft`, and `Equipment` with `total_stats`.
- **`b2d_dialogue`** (`packages/b2d_dialogue`): `DialogueGraph`, `DialogueState`, `DialogueCond`, `DialogueEffect`, and localized `DialogueView` using `b2d.Translations`.
- **`b2d_procgen`** (`packages/b2d_procgen`): `generate_dungeon`, `generate_cave`, `erode_thermal`, `erode_hydraulic` on `b2d.Heights`, and multi-biome `generate_world`.

## Platform distribution extras

- `tools/linux_bundle.py`: bundle non-host Linux shared libraries into `tar`, `appdir`, `appimage`, or `flatpak`.
- `tools/web.py --incremental --compat`: stream web assets via `assets.manifest.json` and emit `game.async.wasm` for browsers without JSPI.
- `tools/android.py --billing --ads --notifications`: opt into Android in-app billing (`b2d.AndroidBilling`), ads (`b2d.AndroidAds`), and push/local messages (`b2d.AndroidMessages`).
- `tools/release.py verify` and `tools/release.py package`: verify all checks and create checksummed release bundles.
