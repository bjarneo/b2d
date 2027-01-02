# Additional graphics backends evaluation

This document evaluates Vulkan, Metal, Direct3D 12, and WebGPU as future graphics backends for b2d alongside the current OpenGL 4.5, OpenGL ES 3.1, and WebGL2 backends.

## Current baseline

b2d renders 2D and 3D scenes through one shared pipeline across all supported targets.

- Linux and Windows desktop use OpenGL 4.5 with persistent mapped buffers and multi-draw indirect calls.
- Android phones and Quest headsets use OpenGL ES 3.1 with tile-friendly framebuffer invalidation.
- Browsers use WebGL2 through `tools/web/b2d.js`.

One GLSL codebase serves all three targets. Adding a second shader language or resource binding model multiplies maintenance cost across every rendering feature.

## Backend comparison

| Backend | Target platforms | Main strengths | Main costs | Priority |
|---|---|---|---|---|
| Vulkan | Linux, Windows, Android, Quest | Explicit memory control, multiview VR, compute shaders, modern driver focus | Large C wrapper, SPIR-V shader pipeline, manual swapchain and barrier management | Medium, first native candidate |
| WebGPU | Modern browsers | Compute shaders, storage buffers, lower JS-to-GPU overhead than WebGL2 | WGSL shader translation, incomplete older browser coverage | Medium, browser successor to WebGL2 |
| Direct3D 12 | Windows | Best vendor tooling on Windows | Windows-only, requires HLSL or DXIL shader compilation | Low while OpenGL 4.5 and Vulkan cover Windows |
| Metal | macOS, iOS | Required for native Apple platforms | Apple-only, requires MSL translation or MoltenVK | Deferred until macOS and iOS targets are active |

## Architectural prerequisites

Before adding a second graphics backend, isolate GPU calls behind one internal render-device interface.

1. Move direct `Gl.*` calls in `src/stream.blood`, `src/target.blood`, `src/scene.blood`, `src/effects.blood`, `src/shadow.blood`, and `src/water.blood` behind a thin backend trait or dispatch layer.
2. Compile shaders from one canonical GLSL source into SPIR-V at build time or load time, then cross-compile to WGSL when targeting WebGPU.
3. Preserve the `while g.next()` immediate-mode game loop and keep 2D quad submission under 10 nanoseconds per call.

## Recommendation

Keep OpenGL 4.5, OpenGL ES 3.1, and WebGL2 as the primary backends for v1.0. Prioritize Vulkan first when moving beyond OpenGL, because Vulkan covers Linux, Windows, Android, and Quest with one API. Pair Vulkan with WebGPU for browsers once WGSL cross-compilation from canonical shaders is automated.
