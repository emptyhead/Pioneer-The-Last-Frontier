# Time Acceleration — Audit Findings

Scope: Verified against `src/Game.h`, `src/Game.cpp`, `src/Pi.cpp`, `src/Space.cpp`, `src/gameconsts.h`. Lua, UI, input bindings, and other save/load consumers were not available for review.

## Confirmed findings

- `src/gameconsts.h`: `PHYSICS_HZ = 60.0`.
- `src/Game.h`: `enum TimeAccel` with `PAUSED`, `1X`, `10X`, `100X`, `1000X`, `10000X`, `HYPERSPACE`.
- `src/Game.cpp`: `s_timeAccelRates[] = {0, 1, 10, 100, 1000, 10000, 100000}`; `s_timeInvAccelRates[] = {0, 1, 0.1, 0.01, 0.001, 0.0001, 0.00001}`.
- `Game::GetTimeStep()` returns `GetTimeAccelRate() * (1.0f / PHYSICS_HZ)`.
- `Game::GetTimeAccelRate()` returns `m_hyperspaceTimeAccelRate` when in hyperspace, otherwise indexes `s_timeAccelRates` by `m_timeAccel`.
- `Game::UpdateTimeAccel()` applies: paused early-return; off-ship cap to 1X; hyperspace state forces `HYPERSPACE`; docking/jumping/undocking cap to 10X; firing alert cap to 1X; nearby-ship alert cap to 10X (skipped when `m_forceTimeAccel`); proximity-based discrete caps (1X/10X/100X/1000X/10000X) when not forced; angular-velocity caps when player AI inactive.
- `Game::SetTimeAccel()` zeroes angular state when increasing above 1X with rotation damping; calls `Ship::TimeAccelAdjust()` when decreasing; emits pause/resume events; resets `m_requestedTimeAccel` and `m_forceTimeAccel` on pause or hyperspace entry.
- `src/Pi.cpp` `GameLoop::Update()` accumulates `deltaTime * GetTimeAccelRate()`, steps with `GetTimeStep()`, caps at `MAX_PHYSICS_TICKS` (default 4), discards accumulator on cap breach, calls `UpdateTimeAccel()` after physics and resets accumulator if rate changed.
- `src/Space.cpp` `Space::TimeStep()` consumes `step` for frame/terrain collision, `UpdateFrame`, `StaticUpdate`, `TimeStepUpdate`, `UpdateOrbitRails`, Lua events/timers.

## Incorrect / incomplete baseline findings

- Baseline lists save/load as a dependency to verify. Provided code shows `Game::ToJson` and `Game(const Json&)` do **not** serialize `m_timeAccel`, `m_requestedTimeAccel`, or `m_forceTimeAccel`. Acceleration state is not persisted across save/load (unless handled elsewhere outside the provided files).
- Baseline describes `UpdateTimeAccel()` as applying restrictions; confirmed, but hyperspace unconditionally overrides the requested rate to `HYPERSPACE`, and `m_forceTimeAccel` skips the nearby-ship alert and proximity blocks entirely.

## Missing dependencies

- Input/UI/Lua bindings: symbols `RequestTimeAccel`, `RequestTimeAccelInc`, `RequestTimeAccelDec`, `GetTimeAccel`, `GetTimeAccelRate`, `GetTimeStep` have no visible callers in the provided files. Need repository-wide search for UI widgets, key bindings, and Lua API exposing time acceleration.
- `force=true` callers: no caller in the provided files passes `force=true`. Need to find external callers and document exactly which restrictions they bypass (nearby-ship alert, proximity loop).
- `Ship::TimeAccelAdjust()`, atmospheric torque, angular input scaling, flight assist, and `Propulsion::BeginAISequentialThrusters()` are referenced in the baseline but not present in the provided files; their interaction with timestep/inverse rate is unverified.

## Unanswered questions

- Where are time-acceleration input/UI/Lua bindings defined, and do they distinguish AUTO vs MANUAL mode?
- Is acceleration state restored after load? If not, what default is applied?
- Which callers use `force=true`, and do they bypass all proximity/alert caps or only some?
- How does `Ship::TimeAccelAdjust()` use the timestep, and what assumptions does it make about discrete rate changes?
- Do any consumers assume acceleration changes only in discrete enum increments?

## Risks for hybrid AUTO/MANUAL design

- **Discrete enum only**: `GetTimeAccelRate()` indexes a static array by `TimeAccel` enum. There is no continuous numeric rate path; introducing arbitrary float rates requires changing the enum, accessor, and all callers.
- **Discrete proximity caps**: `UpdateTimeAccel()` clamps using `std::min(newTimeAccel, Game::TIMEACCEL_10X)` etc. A continuous distance-to-acceleration function cannot be dropped in without rewriting this logic to compare numeric rates rather than enum ordinals.
- **`m_forceTimeAccel` bypass semantics**: Unknown callers may skip entire restriction blocks; hybrid design must define whether MANUAL override can bypass proximity caps and under what conditions.
- **Save/load gap**: Acceleration mode and requested rate are not serialized. AUTO/MANUAL state would be lost on save/load unless `ToJson`/constructor are extended.
- **Accumulator reset**: `UpdateTimeAccel()` returning true zeroes the physics accumulator. Frequent AUTO rate changes could cause visible stutter.
- **Tick cap interaction**: `MAX_PHYSICS_TICKS` discards accumulated time; large variable timesteps from continuous acceleration could exacerbate catch-up loss and collision tunneling.
