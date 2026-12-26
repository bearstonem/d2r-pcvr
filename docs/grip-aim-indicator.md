# Movement skill aiming

VR Settings > Gameplay > Combat > Skills and throws > Movement skill aiming:
Off (default), Left grip, or Right grip. Hold the selected physical grip and cast
Teleport, Leap, Leap Attack, Blade Warp or Whirlwind toward the violet marker. Point farther down for a nearer landing.
Level/upward pointing uses maximum range. Release hides the marker.

Summons use the same marker: Decoy, Valkyrie, Clay, Blood and Fire Golem, the
Druid's ravens, wolves, bear, vines and spirits, Shadow Warrior and Master, and
the Warlock's Goatman, Tainted and Defiler. Without the grip, or with this
setting Off, they go where the casting hand points at the floor (14 cells ahead
when it points level or up). Offline, a summon stops at the last free ground
before a wall; with none, the game picks its own spot. Iron Golem, corpse
skills, Hydra and traps keep their own targeting.

When the marked destination is outside loaded rooms or blocked, the cast searches
back toward the player and uses the farthest available landing on that line.
The native solid-ground check covers the player footprint (size 2). Walls along
the route do not stop the search: Teleport can cross them if it can land beyond.
If no landing exists, the destination remains the player's current position.
Native terrain queries run only in the game-thread cast hooks and are signature
verified. Other native restrictions, including mana, still apply.

The marker stays one violet color at the requested aim point, without pending or
blocked color transitions. The destination is resolved fresh for each cast.
Off preserves existing behavior for the five movement skills and does not calculate this destination.
The selected controller pointer is used directly, without staff, arm or gaze
fallback. Other skills retain their existing behavior.

Tests cover map edges, blocked endpoints, crossing walls, no valid landing,
diagonal and reverse aiming, exact native command propagation and disabled mode.

The existing `gameplay.teleport_skill_aiming` INI key is retained so saved grip
preferences carry over. Native range, movement and skill restrictions still apply.

Blade Warp (390, the repository's native skill-name table) and Whirlwind (151)
use the same explicit destination override while the selected grip is held.
Blade Warp retains its native projectile/impact behavior; Whirlwind retains its
native movement path. Continuous Whirlwind mode always keeps joystick steering,
even while a grip is held or the stick is at rest; its grip marker is hidden.
Grip aiming applies to Whirlwind only outside that mode. Charge
and Dragon Flight retain their enemy-targeting behavior. Other Warlock skills
remain on their existing native aiming path.
