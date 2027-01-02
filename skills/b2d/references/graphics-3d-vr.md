# 2D, 3D, large worlds, and VR

## 2D textures, atlases, skeletons, normal lights, and particles

- Load KTX2 and Basis Universal textures with `g.load_ktx2(path)` for 2D or `g.load_ktx2_texture(path, coat)` for 3D. Use `b2d.parse_ktx2` and `b2d.encode_ktx2_rgba` for direct byte processing.
- Pack sprites from multiple files or pixel buffers into GPU pages with `b2d.AtlasPacker.new(2048, 2)`, `add_file`, `add_pixels`, and `build(mut g)`. Release pages with `atlas.free(mut g)`.
- Build 2D bone hierarchies with `b2d.Skeleton2D`, `add_bone`, `attach`, `play_clip`, `solve`, `solve_ik`, `draw`, and `debug_draw`.
- Shade 2D sprites with up to 8 dynamic `b2d.NormalLight2D` lights using `g.make_normal_light_shader()` and `g.draw_normal_lit(...)`. Generate normal maps from height images with `b2d.normal_map_from_height`.
- Define reusable multi-layer particle blueprints with `b2d.ParticleDef` (`ParticleDef.explosion()`, `ParticleDef.fire()`, `spawn`, `update`, `draw`).
- Apply extended `b2d.Post2D` effects in `g.draw_post`: bloom, vignette, saturation, contrast, chromatic aberration, scanlines, sepia, pixelate, grain, blur, tint, and transitions.

## Tiled maps

- `g.load_map` supports `.tmx`, `.tmj`, and `.json` maps in orthogonal, isometric, staggered, and hexagonal layouts (`MapLayout`).
- Object layers automatically load and inherit defaults from Tiled `.tx` and `.tj` template files.

## 3D lighting, post-processing, and large worlds

- Enable advanced 3D post-processing inside `g.effects(b2d.Effects { .. })`:
  - `ssr` for general-material screen-space reflections.
  - `volumetric` and `volumetric_density` for volumetric light shafts and fog scattering.
  - `taa: true` for temporal anti-aliasing with 3x3 neighborhood variance clamping.
  - `foveation` for VR peripheral shading reduction.
- Bake direct lighting, shadows, and bounce GI onto geometry with `b2d.bake_lightmap` and sample dynamic GI with `b2d.LightProbeGrid.bake` and `sample`.
- Manage localized reflections with `g.bake_reflection_probe`, `b2d.ReflectionProbe`, and `b2d.ProbeVolume.select`.
- Generate LOD chains automatically with `shape.simplify(ratio)` and `g.make_lod_chain(base, look, ratios, distances)`, drawing via `g.mesh_lod`.
- Sequential `KHR_draco_mesh_compression` meshes decode automatically during `load_model`, or directly via `b2d.decode_draco_mesh` and `b2d.encode_draco_mesh`.
- Stream world chunks with `b2d.WorldStreamer.new(cell_size, load_r, unload_r, vertical)` and preserve float precision across huge coordinates with `b2d.FloatingOrigin`.
- Scatter vegetation over `Heights` with `b2d.FoliageLayer.scatter` and clear paths with `erase_circle`.
- Generate physics colliders from visual meshes with `shape.to_collision_mesh`, `shape.to_collision_boxes`, or `w.add_auto_collider`.
- Paint and blend 4-layer terrain textures with `b2d.TerrainSplat` (`paint`, `auto_paint`, `bake_albedo`, `apply_to_heights`).

## Virtual reality

- Open with `Setup { depth: true, samples: 4, vr: true }`.
- Enable foveation with `g.vr_set_foveation(.Medium)` and mixed-reality passthrough with `g.vr_set_passthrough(.AlphaBlend)`.
- Keep frame times within headset budgets using `b2d.DynamicRes.new(90.0, 0.6, 1.0)` paired with `g.vr_effects(base, dyn_res)`.
- Persist room anchors across sessions with `b2d.AnchorStore` (`to_save`, `from_save`), and query eye tracking with `g.vr_eye_gaze()`.
- Handle two-handed grab, hold, throw, and trigger interaction with `b2d.VrGrabber`.
- Handle arc teleportation, snap turns, smooth locomotion, and comfort vignettes with `b2d.VrLocomotion`.
