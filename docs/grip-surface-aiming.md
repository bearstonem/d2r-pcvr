# Grip destination surfaces

Grip skill aiming traces the controller ray against the visible scene depth.
It can continue below the player's floor to a lower platform. A signed surface
normal rejects ceiling undersides and steep faces; missing depth and depth
discontinuities do not count as floors. The existing violet marker is confined
to the hit's height instead of projecting through every height at a map cell.

A one-pixel shader pass produces the hit. Three small readback buffers and
polled GPU fences return it without waiting during normal rendering. Cast
aiming and marker placement consume the same result. Results expire after
100 ms and are rejected after a hand switch, session change, substantial hand
movement or aim rotation. The existing plane/range fallback remains available
when no fresh surface is visible, and native landing validation/backtracking
still runs when casting. Whirlwind joystick steering keeps its priority.

Only visible geometry can be resolved this way: this is not a query for hidden
terrain behind a wall. GPU readback introduces a few frames of latency. Runtime
effect reload/destruction waits for outstanding copies before freeing buffers.

Validation: `grip-aim-test`, `grip-marker-shader-test` (D3D11 WARP, production
shader functions), `effect-passes-test`, `setup-generation-test`, Python setup
generation tests, and production `vrcam.cpp` syntax check. No full game build
or headset test was run. Remaining headset checks: Arcane Sanctuary entrance
to lower waypoint platform; stairs; cave ceilings and columns; rapid aiming,
grip release, area transitions, and both stereo rendering modes.

Setup generation 2 installs the new `D2R_GripSurface.fxh` and updated effect.
