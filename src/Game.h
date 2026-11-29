GameLoop::Update()  [src/Pi.cpp]
  ├─ GetTimeAccelRate()        -> accumulator += deltaTime * rate
  ├─ GetTimeStep()             -> physics step size
  ├─ Pi::game->TimeStep(step)  -> physics simulation
  └─ Pi::game->UpdateTimeAccel()
       ├─ RequestTimeAccel()   (internal, force=false)
       └─ SetTimeAccel()
            ├─ Ship::TimeAccelAdjust()   (when decreasing rate)
            └─ EmitPauseState()

OnPlayerDockOrUndock()  [src/Pi.cpp]
  ├─ RequestTimeAccel(TIMEACCEL_1X)   (force=false)
  └─ SetTimeAccel(TIMEACCEL_1X)

SwitchToHyperspace()  [src/Game.cpp]
  └─ sets m_hyperspaceTimeAccelRate

TimeStep()  [src/Game.cpp, hyperspace exit branch]
  └─ RequestTimeAccel(TIMEACCEL_1X)
