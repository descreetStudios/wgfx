# Renderer TODO — PBR, material maps, IBL, Forward+

## Goal

Move the renderer from the current ad-hoc Lambert/Blinn-Phong shading to:

1. A stable metallic-roughness PBR shading model.
2. Base color, metallic-roughness (ORM), normal, emissive, and occlusion maps.
3. Full IBL (irradiance + prefiltered specular + BRDF LUT + tonemapping).
4. Eventually, a Forward+ (tiled forward) pipeline for many dynamic lights.

Order matters: PBR and the texture/material plumbing should land before ORM maps, full IBL is a separate larger project, and Forward+ comes after IBL so the frame flow and render targets are already stable.

## Current state (why this order)

- `RenderFrame::lights` is uploaded through `FrameUniforms`; the fragment shader loops over up to `MaxDirectionalLights` (4) directional lights.
- Set 0 is a per-frame UBO (view-projection, camera position, light arrays, light count); set 1 is a per-draw dynamic UBO (`ObjectUniforms`: model, normal matrix, base color, metallic, roughness); set 2 is the material texture sampler.
- Material state is duplicated: `MaterialDesc` → `MaterialData` → `ObjectUniforms`.
- `MaterialDesc` has one texture; the material descriptor set has one binding and the pool is sized for one sampler per material.
- `Texture` hardcodes `VK_FORMAT_R8G8B8A8_SRGB`; no linear, float, cubemap, or layer support.
- `Vertex` has no tangent.
- Normal transforms use an inverse-transpose normal matrix uploaded in `ObjectUniforms`.
- One pipeline, cull-none, no blending, no alpha variants.
- Rendering goes directly to the swapchain; there is no offscreen/HDR render-target abstraction.
- `Presenter` owns swapchain, descriptors, uniforms, pipeline, recording, and presentation.

---

## Phase 1 — Pre-PBR organization

### 1. Split frame vs. object uniforms — done

- [x] Split `Uniforms` in `src/vulkan/presenter.cpp` into:
  - `FrameUniforms`: view-projection, camera position, directional light array, light count.
  - `ObjectUniforms`: model matrix, normal matrix, base color, metallic, roughness.
  - Deferred: exposure/environment parameters (Phase 4); normal scale, occlusion strength, emissive factor, alpha cutoff (Phase 1.4 / Phase 3).
- [x] Rebind descriptor sets so frame data is uploaded once per frame, not once per draw.
  - Layout: set 0 = frame, set 1 = object parameters (dynamic UBO), set 2 = material textures.
  - Per-object data uses dynamic uniform offsets.
- [x] Update `src/renderer.cpp` to fill frame and object data separately.
- [x] Update `shaders/triangle.vert` and `shaders/triangle.frag` to match the new binding layout.
- [x] Wire `RenderFrame::lights` into `FrameUniforms`; remove the hardcoded light direction.
- [x] Add `CameraData::position` to the frame uniform (needed for specular and IBL).

### 2. Consolidate material data flow

- [x] Make `wgfx::MaterialDesc` (`include/wgfx/frame.hpp`) the single source of material parameters.
- [x] Store a `MaterialDesc` (or equivalent) inside `MaterialData` in `src/renderer.cpp`, alongside GPU handles.
- [x] Make `DrawItem` reference a material record/index instead of copying `baseColor`, `metallic`, and `roughness`.
- [x] Upload material parameters from one place in `Presenter::update_uniforms`.
- [x] Goal: adding normal/ORM/emissive fields should touch one struct, not four copies.

### 3. Texture format abstraction

- [x] Extend `TextureDesc` in `include/wgfx/frame.hpp`:
  - format: `RGBA8Srgb`, `RGBA8Unorm`, `RGBA16Float`, `RG16Float`
  - type: 2D / cube
  - layer count / face count
  - mip count or `generate_mips` flag
  - sampler options: wrap U/V/W, min/mag filter (glTF samplers)
- [x] Update `src/vulkan/texture.hpp/.cpp`:
  - map the new formats to `VkFormat`
  - create the correct image type and array layers
  - upload 2D, cube-face, and mip data
  - generate mips for linear and sRGB formats
  - keep sRGB only for base color and emissive; ORM/normal/AO must be linear
- [x] Pass the format through `Renderer::create_texture`.
- [x] Add default 1x1 textures for material slots: white, flat normal `(128, 128, 255)`, black emissive.

### 4. Material descriptor growth

- [x] Extend `MaterialDesc` with:
  - `metallicRoughnessTexture` (G = roughness, B = metallic)
  - `normalTexture`, `normalScale`
  - `occlusionTexture` (R = occlusion), `occlusionStrength`
  - `emissiveTexture`, `emissiveFactor`
- [x] Update the material descriptor layout in `src/vulkan/presenter.cpp` to 4–5 combined image sampler bindings.
- [x] Update `create_material_pool` sampler count (`MaxMaterials × bindings`).
- [x] Update `destroy_texture` in `src/renderer.cpp` to scan every texture slot, not just base color.
- [x] Update the sandbox loader to fill the new slots.

### 5. Correct normal transform

- [x] Pass an inverse-transpose normal matrix in `ObjectUniforms`, or compute it in the shader.
- [x] Update `shaders/triangle.vert` to use the normal matrix instead of `mat3(model)`.

### 6. Tangents (needed for normal maps)

- [ ] Decide between:
  - adding `glm::vec4 tangent` to `wgfx::Vertex`, loading `TANGENT` in the sandbox glTF loader, and updating the vertex input layout; or
  - deriving a TBN basis in the fragment shader from screen-space derivatives.
- [ ] Prefer the vertex tangent when the accessor exists; fall back to derivative TBN.
- [ ] Update `src/vulkan/pipeline.cpp` vertex attributes and `wgfx::Vertex` size/offsets.

### 7. Optional pipeline variants

- [ ] Add pipeline variants for opaque, alpha-mask, and alpha-blend materials.
- [ ] Add cull-mode selection for double-sided materials.
- [ ] Add transparent draw sorting (back-to-front).
- [ ] Not required for core PBR; needed for many glTF models.

### 8. Optional Presenter cleanup

- [ ] Extract material/descriptor management from `Presenter` into a `MaterialSystem` or `DescriptorManager`.
- [ ] Extract frame resource management from `Presenter` before IBL adds more passes.
- [ ] Not required for PBR; do it if `Presenter` keeps growing.

---

## Phase 2 — PBR core

- [ ] Replace the Lambert/Blinn-Phong shader with metallic-roughness PBR:
  - GGX/Trowbridge-Reitz normal distribution
  - Smith geometry term
  - Schlick Fresnel
  - energy conservation
  - [x] direct lighting from `FrameUniforms::lights` (Blinn-Phong for now; GGX terms pending)
- [ ] Keep linear-space lighting; base color and emissive textures are sRGB, ORM/normal/AO are linear.
- [x] Add a cheap ambient term so metals are not black before IBL exists. (constant ambient; hemisphere can come with IBL)
- [x] Add exposure/tonemapping only when HDR/IBL lands; until then output linear values to the sRGB swapchain. (no HDR/tonemap yet)
- [ ] Validate with DamagedHelmet, ABeautifulGame, BoomBox, and DragonAttenuation.
- [x] Confirm the sandbox still runs with validation enabled. (DragonAttenuation, validation clean)

---

## Phase 3 — Material maps

- [ ] Sandbox glTF loader:
  - [ ] decode base color, ORM, normal, emissive, and occlusion maps
  - [ ] create ORM/normal/AO textures as linear; base color/emissive as sRGB
  - [x] keep decode failures non-fatal (warn and fall back) (base color only today)
  - [ ] read `normalScale`, `occlusionStrength`, `emissiveFactor`
  - [ ] select the correct `TEXCOORD_n` set
  - [ ] support `KHR_texture_transform` if needed
- [ ] Shader:
  - [ ] sample ORM: `roughness = G * roughnessFactor`, `metallic = B * metallicFactor`
  - [ ] sample normal map and build the TBN
  - [ ] add emissive
  - [ ] multiply indirect/ambient light by occlusion
- [ ] Verify DamagedHelmet is no longer black and no longer needs the dielectric fallback.

---

## Phase 4 — Full IBL

This is the large phase. Do it after PBR and material maps are stable.

### Public API

- [ ] `include/wgfx/frame.hpp`:
  - [ ] add `EnvironmentHandle` (or `TextureHandle` environment) to `RenderFrame`
  - [ ] add `environmentIntensity`, `environmentRotation`, `exposure`
- [ ] `include/wgfx/renderer.hpp`:
  - [ ] `EnvironmentHandle create_environment(TextureHandle equirectangular);`
  - [ ] `void destroy_environment(EnvironmentHandle);`
  - [ ] keep the environment generation internal to `wgfx`; the sandbox only supplies an equirect HDR.

### GPU texture support

- [ ] `src/vulkan/texture.hpp/.cpp`:
  - [ ] HDR float formats (`VK_FORMAT_R16G16B16A16_SFLOAT`, `VK_FORMAT_R16G16_SFLOAT`)
  - [ ] cube image type, 6 layers, per-face upload
  - [ ] per-face and per-mip image views for render passes
  - [ ] explicit mip count and mip-chain creation for prefiltered specular
  - [ ] verify linear filtering support for float formats

### Render-target abstraction

- [ ] Add `src/vulkan/render_target.hpp/.cpp`:
  - [ ] offscreen color/depth images with views
  - [ ] dynamic-rendering begin/end helper
  - [ ] attach a cube face or a specific mip level
  - [ ] fullscreen-triangle pass helper
- [ ] Add an HDR scene target (`RGBA16F`) at swapchain size; recreate on resize.
- [ ] Add a final tonemap pass that reads the HDR target and writes to the swapchain.

### Environment / IBL builder

- [ ] Add `src/vulkan/environment.hpp/.cpp` (or `ibl.hpp/.cpp`):
  - [ ] load/decode equirectangular HDR (`stbi_loadf`) in the sandbox or renderer
  - [ ] upload the equirect as a 2D float texture
  - [ ] convert equirect → cubemap (6 faces)
  - [ ] irradiance convolution into a small cubemap (e.g. 32×32)
  - [ ] specular prefilter: GGX importance sampling into a cubemap mip chain (e.g. 128×128, ~5–6 mips), roughness per mip
  - [ ] BRDF LUT: 2D `RG16F` texture (e.g. 512×512), generated once at startup
  - [ ] store `EnvironmentGPU { cubemap, irradiance, prefiltered, brdfLut }`
- [ ] Generation runs once at startup, not per frame.
- [ ] Add a procedural sky fallback when no environment asset is available.

### Descriptors and uniforms

- [ ] Add an environment descriptor set (or extend the frame set) with:
  - [ ] irradiance cubemap
  - [ ] prefiltered specular cubemap
  - [ ] BRDF LUT
  - [ ] environment sampler
- [ ] Update descriptor pool sizes and set layouts in `src/vulkan/presenter.cpp`.
- [ ] Add to `FrameUniforms`:
  - [ ] camera position
  - [ ] light array (direction, color, intensity)
  - [ ] exposure
  - [ ] environment intensity/rotation
  - [ ] prefiltered mip count

### Shaders

- [ ] `shaders/pbr.frag` (or extend `triangle.frag`):
  - [ ] direct GGX lighting
  - [ ] split-sum IBL: irradiance for diffuse, prefiltered specular × BRDF LUT
  - [ ] `F0 = mix(vec3(0.04), baseColor, metallic)`
  - [ ] AO multiplies indirect diffuse and (optionally) indirect specular
  - [ ] emissive added after lighting
- [ ] `shaders/tonemap.vert/.frag`:
  - [ ] fullscreen triangle
  - [ ] exposure
  - [ ] ACES or Reinhard tonemap
  - [ ] output to the sRGB swapchain
- [ ] `shaders/skybox.vert/.frag`:
  - [ ] sample the environment cubemap
  - [ ] draw after opaque geometry with `depthCompare = LEQUAL`, depth write off, cull front
- [ ] `shaders/equirect.vert/.frag` (or compute): equirect → cubemap
- [ ] `shaders/irradiance.vert/.frag` (or compute): cosine-weighted convolution
- [ ] `shaders/prefilter.vert/.frag` (or compute): GGX prefilter per mip
- [ ] `shaders/brdf_lut.vert/.frag` (or compute): BRDF integration LUT

### Pipelines

- [ ] Add separate pipeline objects (or a small pipeline registry) for:
  - [ ] PBR opaque
  - [ ] skybox
  - [ ] tonemap
  - [ ] equirect conversion
  - [ ] irradiance convolution
  - [ ] specular prefilter
  - [ ] BRDF LUT
- [ ] Each pass needs its own pipeline layout; avoid overloading the single `Pipeline` class with one layout.
- [ ] Consider compute pipelines for irradiance/prefilter/BRDF LUT if the device supports them; otherwise use fullscreen render passes.

### Frame flow

- [ ] Render opaque geometry into the HDR target.
- [ ] Draw the skybox into the HDR target.
- [ ] Run the tonemap pass into the swapchain.
- [ ] Keep the existing depth buffer for the scene pass.
- [ ] Recreate HDR targets on resize alongside the swapchain.

### Sandbox

- [ ] Load an equirectangular HDR environment (absolute path, similar to the glTF path).
- [ ] Pass it to `Renderer::create_environment` and `RenderFrame`.
- [ ] Add a toggle/fallback between ambient-only and IBL for debugging.
- [ ] Verify with DamagedHelmet (metal), ABeautifulGame, and a rough dielectric model.

### Build and tests

- [ ] Add new sources to `CMakeLists.txt`.
- [ ] Add `wgfx_compile_shader` entries for every new shader.
- [ ] Add tests for texture formats, cubemap creation, and environment generation.
- [ ] Update `tests/src/public_headers_test.cpp` if the public API changes.
- [ ] Run the full test suite and the sandbox with validation enabled.

### Validation and performance

- [ ] Check `VK_FORMAT_R16G16B16A16_SFLOAT` color-attachment support.
- [ ] Check linear filtering support for float formats.
- [ ] Confirm cubemap faces/mips are complete and correctly transitioned.
- [ ] Generate IBL assets once at startup; do not convolve per frame.
- [ ] Watch VRAM use for prefiltered cubemaps and the BRDF LUT.
- [ ] Run with validation layers and RenderDoc on the Intel UHD target.

---

## Phase 5 — Forward+ pipeline (after IBL)

Forward+ (tiled forward) adds a depth prepass and a compute pass that builds per-tile light lists,
then shades each fragment using only the lights in its screen tile. 
This replaces the current single/few-light forward path and scales to hundreds or thousands of local lights.

Do this after Phase 4 so the PBR shader, frame flow, and render-target abstraction are stable.

### Prerequisites from earlier phases

- [x] Frame/object uniform split (Phase 1.1).
- [ ] PBR shader with direct lighting (Phase 2).
- [ ] Render-target/depth abstraction and HDR target (Phase 4).
- [ ] Compute pipeline support (new in this phase).
- [ ] Storage-buffer support in `Buffer` (verify; add if missing).

### Public API and light data

- [ ] Add `PointLight` and `SpotLight` to `include/wgfx/frame.hpp`; keep `DirectionalLight` for global lights.
- [ ] Add `std::span<const PointLight> pointLights` and `spotLights` to `RenderFrame`, or use a unified `Light` array with a type tag.
- [ ] Define limits: `MaxLights` (e.g. 4096), `MaxLightsPerTile` (e.g. 256), tile size (16×16).
- [ ] Define attenuation and units (inverse-square with radius windowing; spot cone falloff).
- [ ] Pack lights into a std430-friendly `GPULight` struct (position/radius, color/intensity, direction/type, spot params).

### Depth prepass

- [ ] Add `VK_IMAGE_USAGE_SAMPLED_BIT` (and `VK_IMAGE_USAGE_TRANSFER_SRC_BIT` if building a depth pyramid) to `DepthBuffer` in `src/vulkan/depth.hpp/.cpp`.
- [ ] Add a depth-only pipeline (vertex shader, color writes off, depth write on) for opaque geometry.
- [ ] Render the prepass into the HDR target's depth attachment.
- [ ] Transition depth to `SHADER_READ_ONLY_OPTIMAL` after the prepass and back to depth-attachment for the shading pass.
- [ ] Decide the depth convention explicitly (current: zero-to-one, `LESS_OR_EQUAL`); document the reconstruction math.

### Light culling compute pass

- [ ] Add `src/vulkan/compute_pipeline.hpp/.cpp` (the current `Pipeline` is graphics-only).
- [ ] Add `shaders/light_cull.comp`:
  - [ ] dispatch `ceil(width / 16) × ceil(height / 16)`.
  - [ ] read the 16×16 depth tile and compute conservative view-space min/max depth.
  - [ ] build the tile frustum/AABB in view space.
  - [ ] test each light sphere/cone against the tile bounds.
  - [ ] append light indices to the tile list; clamp on overflow and count/log it.
- [ ] Add storage buffers: `GPULight[]`, `tileLightCounts[]`, `tileLightIndices[]`.
  - [ ] fixed per-tile capacity (simple) vs. global list + per-tile offsets (more complex).
  - [ ] clear counts each frame (`vkCmdFillBuffer`) before dispatch.
- [ ] Upload light data once per frame (host-visible buffer or staging + device-local).
- [ ] Add barriers: prepass depth write → compute depth read; compute writes → fragment shader reads.

### Forward shading pass

- [ ] Update `shaders/pbr.frag` to:
  - [ ] compute the tile index from `gl_FragCoord.xy`.
  - [ ] load `tileLightCounts[tile]` and iterate `tileLightIndices`.
  - [ ] evaluate point/spot direct lighting with the PBR BRDF.
  - [ ] keep directional lights and IBL as before.
- [ ] Use `depthCompare = EQUAL` with depth writes off (prepass already wrote depth), or `LEQUAL` if preferred.
- [ ] Add a debug mode that renders tile light counts or light complexity.

### Descriptors and frame flow

- [ ] Add a light-grid descriptor set (or extend the frame set) for the light storage buffer, tile counts, and tile indices.
- [ ] Update descriptor pool sizes for storage buffers.
- [ ] New frame flow: depth prepass → light culling compute → forward PBR → skybox → tonemap.
- [ ] Recreate tile buffers and descriptor sets on resize (tile count depends on extent).
- [ ] Use the graphics queue for compute initially (most devices support it); add a dedicated compute queue only if needed.

### Sandbox and validation

- [ ] Add a Forward+ demo scene with many colored point lights (grid/orbit) around a model.
- [ ] Add a toggle between simple forward and Forward+ for visual comparison.
- [ ] Verify culling correctness against a brute-force forward path with the same lights.
- [ ] Test 1, 100, and 1000+ lights; check frame time and tile overflow.
- [ ] Test empty tiles, lights behind the camera, large-radius lights, and lights intersecting the near plane.
- [ ] Run validation layers; check compute/storage-buffer barriers.
- [ ] Add tests for tile-grid math and light packing.
- [ ] Add `compute_pipeline.cpp`, `light_cull.comp`, and any new sources to `CMakeLists.txt` / shader targets.

### Optional follow-ups

- [ ] Hierarchical depth pyramid for faster culling.
- [ ] GPU compaction of per-tile light lists (global list + per-tile offsets).
- [ ] Clustered forward (3D clusters) instead of 2D tiles.
- [ ] Shadow maps / light cookies.
- [ ] Bindless light/material access via descriptor indexing.

---

## Ordering summary

1. Phase 1 items 1-5 (uniform split, material flow, texture formats, material descriptors, normal matrix). **Done.**
2. Phase 2 (PBR core).
3. Phase 1 item 6 plus Phase 3 (tangents and material maps).
4. Phase 4 (full IBL).
5. Phase 5 (Forward+).
6. Extensions later: clearcoat, sheen, transmission, iridescence, shadows, bindless materials, MSAA.

## Non-goals for now

- KHR extensions beyond the core metallic-roughness workflow.
- Bindless/descriptor-indexing material systems.
- MSAA, TAA, SSR, SSAO.
- Alpha blending variants unless a target model requires them.
- Clustered (3D) forward, shadow maps, and bindless lighting until Forward+ is stable.
