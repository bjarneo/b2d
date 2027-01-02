# Assets, resource lifetime, and background jobs

Large games load many textures, models, maps, and sounds across levels. `b2d.AssetStore`, `Game.check_leaks`, and `b2d.JobPool` manage shared caching, non-blocking loading, hot reload, and memory budgets while keeping `while g.next()` under your control.

## Shared asset store and level groups

`AssetStore` caches assets by path and tracks which level groups reference each asset. Releasing a level group frees only assets that no other group still uses.

```blood
let store = b2d.AssetStore.open(0)
store.set_budget(b2d.AssetBudget { total: 134217728 })
let _ = store.queue_data("level1", "workspace.blood")
let prog = store.update(mut g, 4.0)
let rep = store.budget_report()
let _ = (prog.fraction, rep.exceeded)
let _ = store.release_group(mut g, "level1")
store.close(mut g)
```

- `queue_image`, `queue_model`, `queue_map`, `queue_sound`, `queue_shader`, and `queue_data` read files on worker threads without blocking the frame loop or multiplayer heartbeats.
- `store.update(mut g, budget_ms)` decodes and uploads completed items within a per-frame millisecond cap and returns a `LoadProgress` snapshot.
- `store.cancel(token)` cancels one queued load. `store.cancel_group(group)` cancels every pending load for a level.
- `store.dependencies(path)` lists external files automatically discovered from `.gltf` URIs and Tiled `.tmx` or `.tmj` tilesets and image layers.
- `store.poll_hot_reload(mut g)` checks file timestamps across cached assets and dependencies, reloading changed textures, shaders, models, maps, sounds, and data files live.

## Resource leak detection

`Game` tracks every live user texture, canvas, mesh, sound, font, 2D shader, 3D shader, skybox, and layer.

```blood
let img = g.make_image(16, 16, Vec.filled<u8>(1024, 255))
let before = g.check_leaks()
g.free_image(img)
let after = g.check_leaks()
let _ = (before.summary(), after.has_leaks())
```

Call `g.check_leaks()` after unloading a level or before `g.close()` to inspect any remaining handles and their estimated memory footprint.

## Background jobs and budgeted work

`b2d.JobPool` runs multi-threaded native C worker threads (with a safe fallback on WebAssembly) for file I/O, pixel premultiplication, fBm heightmap generation, and batch numeric compute.

```blood
let pool = b2d.JobPool.open(2)
defer pool.close()
let job = pool.generate_heightmap(64, 64, 42, 0.06, 4)
let st = pool.state(job)
let _ = st
```

Use `b2d.StepQueue` when you want priority-ordered cooperative tasks inside your own frame budget on the main thread.
