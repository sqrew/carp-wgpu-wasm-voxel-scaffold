# Engine Architecture & Module Map (`carp-wgpu-wasm-voxel-scaffold`)

Real-time WebGPU + Carp->C->WASM 3D voxel, cellular-automata, fluid-structure, and spellcraft engine.

---

## 1. Root Load Order & Acyclic Dependency DAG

`src/main.carp` loads core data structures, shaders, renderer, and gameplay state in strict top-to-bottom Carp declaration order:

1. **Math, Input & WebGPU Platform**: `Vector.carp` -> `input.carp` -> `glfw_backend.carp` -> `scaffold.carp` -> `camera.carp`
2. **Materials & Procedural World**: `materials.carp` -> `world.carp` (`spectral_detail.carp`, `csg.carp`, `world/{strata_profile,structures_types,structures_archetypes,structures_network,biomes,geysers,flora,generate,archive,state}.carp`)
3. **3D RigidBody & ECS Physics**: `physics.carp` (`ecs_world.carp` + `carp-physics-3d/{geometry,bvh,gjk_epa,dynamics,rigidbody,collision,grid,solver,avbd}`)
4. **WGSL Shaders & Uniform Layout**: `shaders.carp` (`shaders/common.carp`, `shaders/render.carp`, `shaders/sim.carp`, `shaders/raycast.carp`, `shaders/sync_chunk.carp`)
5. **WebGPU Renderer & GPU Pass Graph**: `renderer.carp` (`line_pass.carp`, `particles.carp` -> `shaders/particles.carp`, `gpu_readback.h`)
6. **Engine State & Gameplay Subsystems**: `engine.carp`:
   - **Pre-System Layer**: `engine/telemetry.carp` -> `engine/banks.carp` -> `engine/streaming_and_queues.carp` (exposes `EngineState` SoA banks, chunk streaming, `push-voxel-action!`, `push-wake-capsule!`, and `enqueue-explosion!` to gameplay systems)
   - **Gameplay Systems**: `systems/{player,spawning,gold,critters,enemies,mancers,editing,wands,monoliths}.carp`
   - **Post-System Layer**: `engine/fsi_and_explosions.carp` -> `engine/uniforms.carp` -> `engine/loop.carp`

---

## 2. Directory & Module Hierarchy (`src/`)

### `src/shaders/` — WGSL Compute & Render Shaders
| File | Responsibility |
| :--- | :--- |
| `shaders/common.carp` | Single-source `UniformOffsets` (`1,520` floats / `6,080` bytes), `wgsl-uniforms-struct`, and `wgsl-material-entity-structs` |
| `shaders/render.carp` | Concatenates `voxel-wgsl` from `shaders/render/*`: |
| `  render/header_and_ao.carp` | Bindings (`0..14`), fullscreen triangle `vs_main`, box intersection, soft SDF shadows, voxel AO |
| `  render/fracture_and_surface.carp` | Material-aware 3D Voronoi fracture (`eval_fracture_3d`), sub-voxel crag SDF, 2-scale spectral relief |
| `  render/entities_sdf.carp` | Analytical SDFs for Amoebas, Cave Hoppers, Phase Benders, Lawmancers, Shards, and 6-DOF Monoliths |
| `  render/liquids_and_materials.carp` | Beer-Lambert liquid optics, meniscus normals, underwater caustics, blended solid material resolver |
| `  render/far_clipmap.carp` | `640m` L1 outer vista clipmap (`4m` texels) sphere-tracer and detached monolith brick shading |
| `  render/raymarch.carp` | `fs_main`: `2.5m` brick media safe-leap raymarcher, Gargantua / Supernova lensing, volumetric haze |
| `shaders/sim.carp` | Loads GPU simulation compute shaders from `shaders/sim/*`: |
| `  sim/pack_and_copy.carp` | `pack-chunk-wgsl` (`32^3` scoped chunk `f32->f16` pack + zero-read batch clear) and `copy-wgsl` (chunk upload, single-dispatch batched slab clear, surgical solid patch) |
| `  sim/common.carp` | `wgsl-tag-constants`: 32-bit material tag constants, `get_reaction`, `is_slot_unstreamed_u`, `brick4_ip` |
| `  sim/liquid.carp` | `liquid-sim-wgsl`: `4x4x4` Wave64 two-phase hydrostatic/density/reaction liquid CA |
| `  sim/gas.carp` | `gas-sim-wgsl`: `4x4x4` Wave64 two-phase buoyant/combustible/dissipating gas & fire CA |
| `  sim/solid.carp` | `solid-sim-wgsl`: Full-60Hz `4x4x4` Wave64 granular sand, fracture stress, melting/freezing & brush stamps |
| `  sim/field.carp` | `field-sim-wgsl`: `4x4x4` Wave64 temperature, pressure, charge, and near-field `160^3` GI propagation |
| `  sim/vel.carp` | `vel-sim-wgsl`: `4x4x4` Wave64 3D velocity, thermal updrafts, swept wake capsules, black hole gales |
| `  sim/edt.carp` | Separable exact `160^3` sub-voxel Solid EDT (`edt-solid-*`) + `64^3` (`2.5m` brick) Media Safe-Leap EDT |
| `  sim/macro_gi.carp` | `40^3` (`4m` cell) Macro-GI flood (`macro-gi-step-wgsl`) + bilateral `160^3` `f16` light composite |
| `shaders/raycast.carp` | Concatenates `ShadersRaycast.raycast-wgsl` from `raycast/probes.carp` + `raycast/main.carp` (64-lane GPU->CPU readback) |
| `shaders/sync_chunk.carp` | `ShadersSyncChunk.sync-chunk-wgsl`: packs `32^3` toroidal GPU solid + fluid chunk back to CPU archive |
| `shaders/particles.carp` | Loads `particles/{compute,render,bolts,flora_compute,flora_render}.carp` (64-lane `particle-spawn-wgsl`, GPU-compacted `DrawIndirect` 262k particles & 65k flora, 8,192 bolts) |

### `src/world/` — Procedural Terrain, CSG Megastructures, Flora & Chunk Archive
| File | Responsibility |
| :--- | :--- |
| `world/strata_profile.carp` | Run seed, `StrataConfig`, `SurfProfile`, and 2D IFFT spectral surface landforms |
| `world/structures_types.carp` | Stack value types (`CSGSample`, `StructureDesc`, `LinkSeg`, `VertShaft`, `ChunkCSG`) |
| `world/structures_archetypes.carp` | Supercell placement and 10 subterranean CSG megastructure vault evaluators |
| `world/structures_network.carp` | Orthogonal dungeon corridors, helical drop-shafts, and chunk column-mask culling |
| `world/biomes.carp` | 16 surface/subterranean biomes, fluid seeding, morph weights, and `eval-base-sdf-at` |
| `world/geysers.carp` | `64m`-grid relaxation-oscillator geysers and subterranean fumaroles |
| `world/flora.carp` | Stateless CSG botanical synthesizer (trees, hanging vines, glow-bulbs, briars) |
| `world/generate.carp` | `Terrain.generate!` (`32^3` L0 `1m` chunks) and `4x4x4` L1 (`4m`) vista downsampler |
| `world/archive.carp` | `ChunkArchive`: RLE-compressed toroidal chunk edit persistence across window shifts |
| `world/state.carp` | `Chunk` & `World` state, L0/L1 eviction/population, and CPU solid/SDF accessors |

### `src/engine/` — Core State, Streaming, FSI & Frame Loop
| File | Responsibility |
| :--- | :--- |
| `engine/telemetry.carp` | Unclamped rAF / GPU wall-clock EMA pacing (`measure-raw-raf-ms!`) and `Diagnostics` summary logging |
| `engine/banks.carp` | SoA state definitions: `GoldBank`, `VoxelQueue`, `RigBelt`, `MatchBook`, `CritterBank`, `EnemyBank`, `MancerBank`, `WandBelt`, `MonolithBank`, `EngineState` |
| `engine/streaming_and_queues.carp` | L0 (`160m`, `1m`, single-dispatch batched slab eviction + `chunk-streamed-dirty` flush) & L1 (`640m`, `4m`, 4-octant/frame time-sliced) toroidal streaming, `EngineState.create`, `VoxelQueue` & wake-capsule writers |
| `engine/fsi_and_explosions.carp` | Generation-safe GPU->ECS Archimedes buoyancy/drag (`apply-gpu-fluid-forces!`) and anisotropic blast solver (`execute-explosion!`) |
| `engine/uniforms.carp` | `EngineState.update-gpu-uniforms`: packs `UniformOffsets.*` (`1,520` floats), `2,048` ECS entities, and `8,192` bolts |
| `engine/loop.carp` | Fixed/clamped `update!`, background GPU->CPU chunk sync, and `pre-render!` / `render!` / `post-render!` lifecycle |

### `src/systems/` — Gameplay & Creature Subsystems
| File / Directory | Responsibility |
| :--- | :--- |
| `systems/wands.carp` (`wands/*`) | `core`, `spawn`, `impacts`, `fields`, `power_cores`, `cast`, `satchel`, `update` (dual-strip rune workbench, 6-state EM fields, power spells 101..108, 8,192-bolt SoA pool) |
| `systems/mancers.carp` (`mancers/*`) | `core`, `laws_and_orbs`, `casting`, `update` (Phase Benders + 6-Law Geometric Lawmancers, 4-orb telekinetic halo, vacuum parries) |
| `systems/monoliths.carp` | Connected-component Flood-Fill island detachment, 6-DOF RigidBody promotion, `copy-wgsl` surgical patch & re-weld |
| `systems/editing.carp` | Alchemical Rig (`[1..4]` stances), 2 Lock-on-Fill tanks, Big Succ / Bellows / Solid Sack, MatchBook flicking |
| `systems/critters.carp` | 16-slot chemoreceptive Ditto-Amoebas (fluid drinking, pseudopod locomotion, mitosis) |
| `systems/enemies.carp` | 16-slot camouflaged Cave Hoppers (GPU LOS ambush leaps, tongue lash, elemental reactions) |
| `systems/player.carp` | Capsule movement, coyote/ledge mantle, swim/buoyancy coupling, flight toggle |
| `systems/gold.carp` & `spawning.carp` | Physical gold nugget drops/magnetism and sandbox debug spawners |

---

## 3. GPU Volume & Buffer Layout

| Resource | Dimensions / Size | Format | Role |
| :--- | :--- | :--- | :--- |
| `read_buf` / `write_buf` | `160^3` (`16.38 MB` x2) | `vec4<f32>` | Ping-pong L0 solid `(mat_id, sdf_dist, stain_or_seed, temp_stress)` |
| `voxel_texture` | `160^3` (`8.19 MB`) | `rgba16float` | Packed L0 solid 3D texture sampled by raymarcher, flora & particles |
| `liquid_gpu_buf` / `liquid_texture` | `160^3` (`16.38 MB` + `8.19 MB`) | `vec4<f32>` / `rgba16float` | L0 liquid `(liq_id, volume, custom, sleep_clock)` |
| `gas_gpu_buf` / `gas_texture` | `160^3` (`16.38 MB` + `8.19 MB`) | `vec4<f32>` / `rgba16float` | L0 gas & fire `(gas_id, density, life, sleep_clock)` |
| `field_a` / `field_b` / `light_texture` | `160^3` | `vec4<f32>` / `rgba16float` | Thermal/pressure/charge field + composited near/macro 3D GI `(r, g, b, sky_vis)` |
| `vel_buf` / `vel_texture` | `160^3` | `vec4<f32>` / `rgba16float` | 3D velocity + dynamic shockwave pressure `(vx, vy, vz, pressure)` |
| `media_texture` | `64^3` (`2.5m` bricks) | `rg16float` | Exact 3D Euclidean distance (`m`) to nearest liquid/gas (`r`) & GI glow (`g`) |
| `macro_gi_a` / `macro_gi_b` | `40^3 + 1` (`256 KB` x2) | `vec4<f32>` | Coarse `4m` cavern GI flood (`~75m` reach; slot `[64000]` tracks toroidal shift) |
| `far_solid_texture` | `160^3` (`4m` = `640m` span) | `rgba16float` | L1 outer toroidal vista clipmap (`mat_id, sdf_dist, biome_aux, 0`) |
| `rigid_brick_texture` | `128 x 32 x 32` | `rgba16float` | 16-slot (`32^3` each) detached 6-DOF Voxel Monolith brick atlas |
| `hit_buffer` | `624 x vec4<f32>` (`2,496 B`) | `vec4<f32>` | 64-lane async GPU->CPU readback (crosshair hit, succ probes, FSI, Hopper/Mancer LOS, blast trigger) |

---

## 4. Balanced 60 Hz GPU Simulation & Render Schedule (`Renderer.draw`)

To sustain 60 FPS on GCN4 / Polaris (`Radeon RX 580`, Wave64, `2 MB` L2) without choppy falling sand, `Renderer.draw` alternates **Even** and **Odd** CA half-steps (`30 Hz` each for slow fluids/fields) while running **`solid-sim` + `voxel_texture` pack every single frame (`60 Hz`)**:

- **Even Frames (`sim-tick & 1 == 0`) — Single Unified Compute Submission**:
  1. `vel-sim` (`64,000` `4x4x4` Wave64 bricks, delta-gated inline `f16` pack) + `copy -> vel_texture`
  2. `gas-sim` (`64,000` `4x4x4` Wave64 bricks, delta-gated inline `f16` pack)
  3. `solid-sim` (`64,000` `4x4x4` Wave64 bricks — **60 Hz every frame**, delta-gated inline `f16` pack) + `copy -> voxel_texture` & `gas_texture`
  4. `edt-media` (`seed -> X -> Y -> Z+pack -> media_texture`, `64^3` bricks via dedicated `edt_scratch_a/b`)
  5. `raycast` (`1` Wave64 workgroup -> async `hit_buffer` readback) + `flora-compute` (atomic `flora_active_ids` compaction) + `particle-spawn` (`1` Wave64 workgroup when spawning) + `particle-compute` (atomic `particle_active_ids` compaction), all on the same `WGPUCommandEncoder`
- **Odd Frames (`sim-tick & 1 == 1`) — Single Unified Compute Submission**:
  1. `liquid-sim` (`64,000` `4x4x4` Wave64 bricks, delta-gated inline `f16` pack)
  2. `solid-sim` (`64,000` `4x4x4` Wave64 bricks — **60 Hz every frame**, delta-gated inline `f16` pack)
  3. `field-sim` (`64,000` `4x4x4` Wave64 bricks, inline `voxel_half_out` sync on solid edits)
  4. `edt-solid` (`seed -> X -> Y -> Z`, `160^3` exact sub-voxel SDF repair — **dirty-gated** via `solid-edt-dirty`, inline `f16` pack) + `copy -> voxel_texture` & `liquid_texture`
  5. `macro-gi-step` (x2 ping-pong at `40^3`) + `pack-light-macro -> light_texture` (early-exits `sol_sdf <= -0.42`)
  6. `raycast` (`1` Wave64 workgroup -> async `hit_buffer` readback) + `flora-compute` + `particle-spawn` + `particle-compute` (all on the same `WGPUCommandEncoder`)
- **Every Frame — Single Unified Render Pass (`run-unified-scene-pass`)**:
  - `voxel-raymarch` (`fs_main` clears color/depth & writes hardware `frag_depth`) -> `flora-render` (`wgpuRenderPassEncoderDrawIndirect` @ offset `0`, tests & writes `Depth24Plus` for visible strands only) -> `bolt-render` -> `particle-render` (`wgpuRenderPassEncoderDrawIndirect` @ offset `16` for live particles only), all inside **one `WGPURenderPassEncoder`** with `depthStoreOp = WGPUStoreOp_Discard` (plus `line-pass` only when debug wireframes are active).
- **Cross-Phase Stamp Retention (`VoxelQueue.clear-phase-actions!`)**:
  - Solid actions (`|mat| < 256`) clear immediately since `solid-sim` ran this frame; liquid actions (`256..511`) injected on an Even frame survive once into the Odd `liquid-sim` frame; gas actions (`>= 512`) injected on an Odd frame survive once into the Even `gas-sim` frame.

---

## 5. Single-Source `Uniforms` Map (`UniformOffsets`)

Defined once in `src/shaders/common.carp` and packed in `src/engine/uniforms.carp`:

| Float Range | `UniformOffsets.*` | WGSL Field | Contents |
| :--- | :--- | :--- | :--- |
| `0..3` | `TIME`, `WIDTH`, `HEIGHT`, `BRUSH-RADIUS` | `time..brush_radius` | Elapsed time, viewport size, edit radius |
| `4..19` | `CAM-POS`, `CAM-DIR`, `CAM-RIGHT`, `CAM-UP` | `cam_pos..cam_up` | Camera basis; `.w` = `flashlight`, `win_cx`, `win_cy`, `win_cz` |
| `20..35` | `SUN-DIR`, `HIT-POS`, `EDIT-PARAMS`, `SOLID-PARAMS` | `sun_dir..solid_params` | Sun vector, crosshair hit, spawn mats, pending-slot mask `m0..m1` |
| `36..39` | `ENTITY-COUNT`, `WAKE-COUNT`, `FRAME-COUNT`, `SPELL-LIGHT-COUNT` | `entity_count..pad3` | Active counts for entities, wake capsules, frame index, spell lights |
| `40..55` | `VIEW-PROJ` | `view_proj` | `mat4x4<f32>` camera view-projection matrix |
| `56..99` | `FLASK-POS`, `FLASK-ACTION`, `MATCHES`, `MATCH-INFO` | `flask_pos..match_info` | Dual tank locks, Rig stance/lantern, 8 lit matches, `VoxelQueue.count` |
| `100..235` | `CRITTER-POS..CRITTER-COLORS` | `critter_pos..critter_colors` | 16-slot Amoeba / Mancer / Halo-Orb GI emitters & glow bitmask |
| `236..747` | `VOX-POS`, `VOX-ACT` | `vox_pos`, `vox_act` | 64-slot CPU->GPU spherical/capsule brush, spell, and law stamps |
| `748..843` | `HOPPER-POS`, `MANCER-POS`, `MANCER-MAT` | `hopper_pos..mancer_mat` | 16 Cave Hopper LOS probes + 4 Ecomancer 20-ray supply scanners |
| `844..1227` | `WAKE-P0`, `WAKE-P1`, `WAKE-VEL` | `wake_p0..wake_vel` | 32 swept rigidbody/projectile velocity & shockwave capsules |
| `1228..1483` | `SPELL-LIGHTS`, `SPELL-COLORS` | `spell_lights..spell_colors` | 32 dynamic wand bolt / power-spell 3D GI point lights |
| `1484..1515` | `BH-POS`, `BH-COL` | `bh_pos`, `bh_col` | Up to 4 active Gargantua Black Holes & Solar Supernova Stars |
| `1516..1519` | `WIN-MASK` | `win_mask` | Toroidal `5x5x5` pending-stream bitmask words `m2..m5` |

---

## 6. Build & Local Server

```bash
# Compile Carp -> C -> WebAssembly (index.js + index.wasm)
/home/sqrew/Desktop/carp-wgpu-wasm-voxel-scaffold/build.sh

# Serve locally on http://localhost:8000
python3 -m http.server 8000 -d /home/sqrew/Desktop/carp-wgpu-wasm-voxel-scaffold
```
