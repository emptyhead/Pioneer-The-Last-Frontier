# Global City-Scale Blueprint

No code changed. Three independent compile-time scale factors. No runtime configuration or settings UI. Collision scaling by vertex scaling.

## 1. Scale factors

Define three developer-controlled compile-time constants in a central location consistent with the project's existing conventions.

Initially, all three are `1.0`.

| Constant | Factor | Governs |
|---|---|---|
| `CityBuildingScale` | `S_b` | Building width, depth, height, collision mesh and instance render scale |
| `CityLayoutScale` | `S_l` | Cell size, spacing, districts, road positions, domes, gardens and ground sampling |
| `CityViewScale` | `S_v` | Draw, fade and culling distances |

These are independent factors, not user-facing settings. Changing them requires rebuilding the game and restarting it. No configuration loader, settings-window controls, live reload or regeneration mechanism is required.

The core invariant from the source investigation: `building metres / CELL` is what `GetModelSize` measures in cells. `S_b` changes the numerator; `S_l` changes the denominator.

Equal factors preserve the existing relative proportions. `S_b > S_l` makes buildings larger relative to the city, which is the primary objective.

## 2. Where each factor is applied

**`S_l` — one multiplication at the source.**

`CityLayout::CELL` becomes `50.0 * S_l`, and `CityOnPlanet::CELLSIZE` must derive from it rather than being a second literal (confirmed: two independent declarations of 50 today).

Everything else in the layout follows automatically: `m_ext`, `m_n`, `m_x0`, `m_step`, `m_m`, `m_lookN`, `CellX/CellZ`, `m_port` from `Facts::portCells`, and the cell-based layout calculations.

Two constants must scale with `S_l` explicitly, or per-cell work may exceed the shader's hard 24-item loops (`GROUND_CELL_MAX`, `CITY_CELL_MAX_LIGHTS`) and roads/lights may silently vanish:

- `CityLayout::LOOKUP_CELL` (100.0)
- `CityOnPlanet::LIGHT_GRID_CELL` (40.0)

**Important starport arithmetic check:** the original investigation suggested that `portCells` shrinks in cell count as `CELL` grows, leaving the physical starport dimensions unchanged. However, the expression `m_cityRadius += stationSizeMax * CELLSIZE` does not necessarily remain fixed in metres if `CELLSIZE` changes. Verify how `stationSizeMax` is calculated and whether this expression needs adjustment. Do not assume the starport remains physically unchanged until this is confirmed.

**`S_b` — collision first, then render.**

In `LoadBuildingType`, after `CreateCollisionMesh()`, build a scaled copy of the vertex vector and construct the `GeomTree` from it.

Confirmed requirement: `GeomTree`'s constructor derives `Edge::len`, `Edge::dir`, `m_radius`, `m_aabb`, `m_triAABBs`, `m_edgeAABBs` and both BVH trees from the vertices. `Geom` holds a `const GeomTree *` with no scale member.

`ApplyRotationOnly` applies the raw 3×3 and `Inverse()` is a transpose, so a scaled transform would enter `transTo` as `S_b²` and corrupt `edge.len` versus `isect.dist`.

**Never scale the collision transform.**

Verify ownership and lifetime carefully: the scaled collision mesh and its `GeomTree` must remain valid for every building instance that references them. Do not mutate a shared original mesh if that would affect other building types.

Then set `CollMesh::SetRadius` and `GetAabb()` from the scaled AABB, so `GetModelSize`, `clipRadius`, `tryPlot` and `RenderShadowCaster` read consistent dimensions.

`minX/maxX/minZ/maxZ/height` scale by `S_b`.

Visual instances use the one legitimate scale transform: render-only, in `PrecalcInstanceTransforms`:

`orient * RotateY(yaw) * ScaleMatrix(S_b)`

Verify that all relevant rendering paths use these shared transforms, including shadow rendering. Check mesh origins and coordinate conventions so scaling does not displace buildings.

**`S_v` — distance constants only.**

Scale these constants:

- `GROUND_RANGE`
- `SQRMAXCITYDIST`
- `LIGHTS_FADE_NEAR/FAR`
- `FORCEFIELD_FADE_NEAR/FAR`
- `GARDEN_RANGE`

Preserve the confirmed ordering:

`GROUND_RANGE < LIGHTS_FADE_NEAR < SQRMAXCITYDIST`

`SQRMAXCITYDIST` is a hard 100 km early-out in `SpaceStation::Render` and will clip a large city if left fixed.

No change needed to `CITY_DOT_FULL/GONE`: the dot-to-glow handoff distance is already proportional to `cityRadius` via `pixelsPerRadian`.

## 3. Remaining constants

| Scale with `S_l` | Scale with `S_b` | Stay fixed |
|---|---|---|
| `LOOKUP_CELL`, `LIGHT_GRID_CELL` | `minX/maxX/minZ/maxZ/height` | Road widths `ARTERIAL_*`, `CENTRE_*`, `LOCAL_*` |
| `STEEP_CELL` 10, `STREET_CLIMB` 5, `Smooth(6,16)` | `weightOf`'s 120/90/60 height divisors | `SETBACK_MARGIN` 1.5, `PLOT_MARGIN` 2.0, `BUILDING_CLEARANCE` 0.5 |
| `weightOf`'s 1500 heart radius | `FACADE_*`, `FLOOD_*`, `PAD_LIGHT_*`, `GARDEN_LAMP_*` | `LAMP_SPACING`, `MAIN_LAMP_SPACING`, `LAMP_HEIGHT` |
| `FORCEFIELD_CLEARANCE` 20, `FORCEFIELD_SKIRT` 40 | — | `CELLMAX` 32, `MIN_PATCH` 12, `LOOKUP_MAX` 24, `MAX_DOMES` 8, `TEXEL_WIDTH` 1024 |
| `GARDEN_LAMP_RIM` 70, `GROUND_GARDEN_RIM` 60, `reach = a + 100.0` | — | `GROUND_BUSH_CELL` 5, `GROUND_FLOWER_*`, `GROUND_SLAB` 4.0 |
| `m_step` (follows `CELL` automatically) | — | `heightRatio`, `radiusScale`, `fillOf`/`weightOf` probabilities, `FORCEFIELD_STRUT_MIN/MAX` 2/12 m |

`STEEP_CELL`, `STREET_CLIMB` and the `Smooth(6,16)` damping are absolute metre differences measured across one cell (confirmed: `m_slope = hi - lo`, not a gradient).

Left fixed, a larger `S_l` silently shrinks buildable land and thins the street grid. Buildings can disappear without hitting a clamp. Scaling these values with `S_l` is therefore important.

The starport does not automatically scale with the buildings. Its intended physical relationship to the scaled city must be decided explicitly. See the starport arithmetic check in Section 2.

Other constants marked fixed should remain so initially, but verify their consequences at larger scales. In particular, unchanged road widths, setbacks, clearances and lamp dimensions will become proportionally smaller relative to the city or buildings. This may be intentional.

## 4. Implementation order

Each stage should be implemented and tested independently. Do not combine multiple stages into one large patch. Report changed files, explain the changes and run relevant tests after each stage. Wait for approval before proceeding.

**Stage 0 — Single-source CELL/CELLSIZE**

Make `CityOnPlanet::CELLSIZE` derive from `CityLayout::CELL` instead of maintaining a second independent literal.

Gate: with all scale factors at 1.0, confirm functionally identical city layout and dimensions.

**Stage 1 — View scale (`S_v`)**

Apply `S_v` to the visibility, lighting and culling distances listed in Section 2. No geometry changes.

Gate: city ground, buildings, lights and forcefields remain visible at the intended scaled distances. Check the interaction between `GROUND_RANGE` and `SQRMAXCITYDIST`.

**Stage 2 — Building scale (`S_b`)**

In `LoadBuildingType`, create scaled collision vertices, construct the `GeomTree` from them, and establish correct `CollMesh` ownership and lifetime.

Scale the building dimensions and apply `ScaleMatrix(S_b)` to render-only instance transforms in `PrecalcInstanceTransforms`.

Keep `S_l = 1`.

Gate: collision behaves correctly; rendered buildings match collision dimensions; no unexpected `CELLMAX` truncation within the intended scale range; no significant increase in `tryPlot` failures.

**Stage 3 — Layout scale (`S_l`)**

Scale `CELL`, `LOOKUP_CELL`, `LIGHT_GRID_CELL`, `STEEP_CELL`, `STREET_CLIMB`, `Smooth(6,16)` and the other layout-dependent constants identified in Section 3.

Keep `S_b` independently adjustable.

Gate: segments per lookup cell and lights per grid cell remain within expected capacity. Check terrain grounding, buildability and road density. Watch for the `"too many night lights"` warning.

**Stage 4 — Optional city-radius scaling**

Only implement this if a physically larger overall city is wanted beyond the effects of building and layout scaling.

Any radius adjustment must be mirrored in `GetCitySummary`, which re-derives the flavour and radius without constructing the city.

Investigate `TerrainErosion::CITY_KEEP_M` and `CITY_FADE_M` (15/30 km absolute). If the city radius grows beyond their intended range, erosion may cut into the designed ground beneath the city. Scale or otherwise account for these thresholds if necessary.

This stage is optional and should not block the three core scale factors.

## 5. Validation

- `S_b = S_l = S_v = 1.0` must reproduce functionally identical output to the original: layout, building list, building dimensions, light count and visibility behaviour.
- `S_b = 2, S_l = S_v = 1` isolates building growth. Check collision, rendering, no unexpected `CELLMAX` truncation and no significant `tryPlot` failure increase.
- `S_l = 2` alone must not change segments-per-lookup-cell or lights-per-grid-cell beyond expected tolerances. Watch for the `"too many night lights"` warning.
- Compare `SEAMS` log output before and after: grounding changes should be visible.
- Test combinations where `S_b > S_l`, since making buildings larger relative to the city is the primary objective.
- Test a clean process restart after changing compile-time constants. Existing city instances are not expected to update dynamically.

Determinism is expected to remain safe: `Random::Double(min,limit)` and `Int32(min,max)` each consume one `mPCG()` draw, so scaling bounds does not shift the random sequence. Nevertheless, verify generated building lists and placement in the baseline test.

## 6. Open risks

**Runtime-only:**

- Whether 24 items per cell are exceeded at larger `S_l`.
- Actual per-type `cellSize` headroom at the intended `S_b/S_l` (requires the model assets).
- Where the 1024 light-map capacity becomes limiting.
- Building sink on slopes due to the 5-sample minimum and wider corner spread.
- Dome skirt burial.
- Whether the forcefield fit loop still clears the tallest scaled building.
- Whether unchanged clearances and road widths produce acceptable results at larger scales.

**Source-level, minor:**

- `TerrainErosion::AddCity`: is valley levelling starport-tied like `LevelSites`?
- `BaseSphere::GetDrawnRadius` for walkers on scaled ground.
- The exact starport radius arithmetic involving `stationSizeMax`, `portCells` and `CELLSIZE`.
- Ownership and lifetime of scaled collision meshes and their `GeomTree` instances.

These should be resolved only where necessary for the relevant implementation stage. Do not restart the broad source investigation.
