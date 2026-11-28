# Time Acceleration — Existing Architecture Baseline

Status: Initial investigation; findings require source verification.
Scope: Read-only investigation. No implementation decisions approved.

## Target behaviour

Hybrid time acceleration:

- AUTO: game continuously calculates desired acceleration from distance/context.
- MANUAL: player selects desired acceleration.
- Both modes obey the same distance-derived maximum.
- Manual mode must never bypass the distance restriction (unless for debug purposes).
- Intended final relationship:

  `actual = min(requested, distance_limit)`

- A continuous distance-to-acceleration function is being considered to replace discrete distance-based steps.

This is a design target, not a description of current behaviour.

## Existing architecture (from initial investigation)

### Acceleration state — `src/Game.h`, `src/Game.cpp`

- `Game::TimeAccel` enum:
  `PAUSED`, `1X`, `10X`, `100X`, `1000X`, `10000X`, `HYPERSPACE`.
- Rate array: `0, 1, 10, 100, 1000, 10000, 100000`.
- Inverse rate array: `0, 1, 0.1, 0.01, 0.001, 0.0001, 0.00001`.
- `GetTimeStep()` returns `GetTimeAccelRate() / PHYSICS_HZ`.
- `PHYSICS_HZ = 60`.

State variables:
- `m_requestedTimeAccel`: requested acceleration.
- `m_timeAccel`: actual acceleration.
- `m_forceTimeAccel`: force flag that may bypass some restrictions.

Main functions:
- `RequestTimeAccel()` sets the request and force flag.
- `RequestTimeAccelInc()` / `RequestTimeAccelDec()` change the discrete request.
- `UpdateTimeAccel()` applies restrictions and determines actual acceleration.
- `SetTimeAccel()` applies actual acceleration and side effects.

`UpdateTimeAccel()` reportedly applies:
- Paused and hyperspace special handling.
- Docking/jumping/undocking cap of 10X.
- Firing alert cap of 1X.
- Nearby-ship alert cap of 10X unless forced.
- Proximity restrictions when not forced.
- Angular-velocity restrictions when player AI is inactive.

`SetTimeAccel()` reportedly:
- Resets rotational state when acceleration increases and rotation damping is enabled.
- Calls `Ship::TimeAccelAdjust()` when decreasing acceleration.
- Emits pause/resume events.
- Resets requested acceleration and force state when entering paused or hyperspace states.

### Simulation loop

`src/Pi.cpp` — `GameLoop::Update(deltaTime)`:
- Accumulates `deltaTime * GetTimeAccelRate()`.
- Uses `Game::GetTimeStep()` as the simulation step.
- Runs up to `MAX_PHYSICS_TICKS` (default 4).
- Calls `Game::TimeStep(step)` for each tick.
- Discards accumulated time if the tick cap is exceeded.
- Calculates render interpolation alpha.

`src/Game.cpp` — `Game::TimeStep(step)`:
- Advances game time.
- Calls `Space::TimeStep(step)` and sound updates.
- Handles hyperspace transitions.

`src/Space.cpp` — `Space::TimeStep(step)`:
- Runs frame and terrain collision.
- Updates frames and bodies.
- Runs static updates and body physics.
- Updates orbital rails.
- Processes Lua events/timers and body changes.

### Physics and timestep

`src/gameconsts.h`: `PHYSICS_HZ = 60`.

The effective simulation step grows with acceleration:
`step = acceleration_rate / 60`.

At 10,000X, a physics step represents approximately 166.7 simulation seconds.

`DynamicBody::TimeStepUpdate()` integrates velocity, angular velocity, rotation and position using the supplied timestep.

`Frame::UpdateOrbitRails()` uses the timestep for orbital displacement and finite-difference velocity calculations.

Collision and frame-transition checks occur during simulation steps. Large steps therefore risk coarse collision handling, inaccurate movement and abrupt frame transitions.

The tick cap limits catch-up work; it does not keep the individual physics timestep small.

### Other known dependencies

- `Propulsion::BeginAISequentialThrusters()` enables sequential thrusters only at 1X.
- Player autopilot requests 1X.
- AI commands and propulsion methods use the current physics timestep.
- `Ship::TimeAccelAdjust()` adjusts velocity when acceleration is decreased.
- Atmospheric torque uses inverse acceleration rate.
- Player angular input is scaled by inverse acceleration rate.
- Flight assist and speed limiting use the supplied timestep.

### Known restrictions / safeguards

- Proximity caps.
- Combat alert caps.
- Docking/jumping/undocking caps.
- Angular-velocity restrictions.
- Rotation damping when increasing acceleration.
- Velocity adjustment when decreasing acceleration.
- Physics tick cap.
- AI collision and suicide-recovery logic.
- Speed limiter and frame-transition handling.

## Investigation gaps — verify these first

1. Exact proximity-limit algorithm: thresholds, distance calculation, body selection, reference-body logic and boundary behaviour.
2. All callers and invocation timing of `UpdateTimeAccel()`.
3. Every use of `TimeAccel`, enum values, rate arrays and acceleration accessors throughout the repository.
4. Every caller using `force=true`, and precisely which restrictions it bypasses.
5. Lua, UI and input bindings for acceleration controls.
6. Save/load, configuration and persistence dependencies.
7. Hyperspace entry, exit and special acceleration assumptions.
8. Collision-space, terrain and frame-transition behaviour at large timesteps.
9. Whether any systems depend on acceleration changing only in discrete increments.
10. Whether any consumers assume the multiplier is an enum rather than a numeric rate.

## Investigation rules

- Verify this baseline against the current source before relying on it.
- Treat unverified statements as hypotheses, not facts.
- Prefer exact file paths, symbols and line references.
- Search for all callers and consumers, not just the apparent main implementation.
- Do not modify source files.
- Do not implement the target design yet.
- Record newly discovered facts, uncertainties and contradictions in the investigation report.
