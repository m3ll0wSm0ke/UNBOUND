# UNBOUND architecture (0.6.6-dev)

One plugin, one dependency (ViceHook), no other mod needed.

| Module | File | Does |
|---|---|---|
| Core, compatibility, menu | `plugin.cpp` | start-up, build check, menu, free-roam gate |
| Settings / state / log | `config.*`, `state.*`, `files.*`, `log.*` | as before |
| Companion unlock | `companion.*` | the other lead |
| Weapon zones | `weapons.*` | watches the game's own blocking calls and lifts them |
| Story tracker, protection, consequences, recovery | `story.*` | makes protected characters killable near the player, records attacks and deaths, brings back on evidence |
| Engine level | `engine.*` | hooks on the game's own checks, GPL-3.0, from Classic Mode |
| Story clock | `clock.*` | free roam or mission, without freezing the game |
| WASTED cover | `cover.*` | tells scripts the partner is alive in free roam |
| Hospital | `hospital.*` | the partner's double, the stay, the swap lock |
| Ambulance | `ambulance.*` | fetches whoever lies there; used by the hospital |
| Calm places | `places.*`, `adults.h` | running, reactions and killable adults where the game restricts weapons |
| NPC inspector and copies | `inspector.*` | one chosen person |
| Integrations | - | not built |

## Engine level
- At start-up the first bytes of 48 functions and 11 calls are compared with what is expected. If fewer than 90% fit,
  nothing is hooked and the script level works alone.
- Five rules, switched at once for all threads: zones, firing, melee, partner, story. All off outside free roam.
- "In a restricted place" = the game restricted the player's weapons there within the last 2 seconds.
- Someone the player goes for is remembered (32 at most) with what was lifted. What the game sets on them meanwhile is
  remembered too. Both are put back by `tick()`.
- Left alone: non-combatants (the game's own mark; known adults in calm places excepted), vehicle theft, jump and climb rules, other people's weapons.
- Not put back when switched off: the safe zone's ban flag on the player, until the game sets it again.

## Weapon zones
Reacts in the frame after a script blocks weapons; otherwise one check every 250 ms. A script that insists gets at most
20 answers in 10 s, then a 5 s pause. Off in missions, loading and cutscenes. Reactions, witnesses and police are not touched.
The selection block is not re-imposed when switched off (leave and re-enter the place): re-imposing it could leave the
player without weapons for good. `DISABLE_PLAYER_FIRING` is asked for each frame and can only be logged.

## Recovery
In a mission, when a game script asks for a character the player killed and the game says they are dead: revive, three
tries at most. UNBOUND never spawns the body itself, so it can't make a second one. Free roam: the dead stay dead.

## Defaults
Everything is on from the start and can be switched off in game. Choices are saved.

## Side effect to know
With the companion unlock on Maximum, or with the engine level off, the other lead is taken out of the player's group in free roam, so they may stop following.
