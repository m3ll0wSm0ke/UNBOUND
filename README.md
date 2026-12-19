# UNBOUND

A story mode mod for GTA VI on PC, by m3ll0w.

> **This is a test version (0.6.9-dev).** It is still being built. The swap lock worked in the game. The ambulance came
> in 0.6.6-dev, but not always. The fix for that, a medic carrying the body, and shooting the people at the motel pass the
> offline tests but have **not been played yet**.
> Expect bugs, and back up your saves first.

## What it does

The game protects many characters and takes your weapons away in many places. UNBOUND lifts those limits while you are in
free roam. During missions it steps back, so the story plays the way the game wants. Everything is on from the start, and
everything can be switched off in game.

| Feature | What you get | Tested in the game? |
|---|---|---|
| Attack your partner | As Jason you can shoot and kill Lucia, and the other way round | Killing Lucia as Jason worked |
| Hospital | Your partner drops dead in front of you, without the WASTED screen, and is in hospital for 3 minutes (1, 3, 5 or 10). You can't swap to them until they are healed | Mostly worked in 0.6.4-dev. One kill with a single shot still gave WASTED. If a swap gets through, you are put straight back: worked in 0.6.6-dev |
| Ambulance | An ambulance drives up, two medics see to your partner and take them away. If it can't get there, or you attack it, the body disappears once you leave | Came once in 0.6.6-dev, called off too early in 0.6.8-dev. Fixed since, and a medic now carries the body; not played yet |
| Gore on your partner | Parts you shoot in the last 10 seconds before they die come off the body, and you can go on shooting at it. A head shot kills at once. The body stays that way until it is taken away | Failed in 0.6.8-dev: the game refuses it for the two leads. Lifted for the body since, not played yet |
| Weapons everywhere | Keep, fire and swing your weapons in places where the game takes them away | Not yet |
| Clubs, bars, shops and other calm places | You can run and sprint there, people notice when you attack someone, and adults there can be killed | Not yet |
| Story characters can die | Protected story characters can be hurt and killed in free roam | Not yet |
| Story protection | If a mission asks for someone you killed, UNBOUND tries to bring that one character back. It never skips missions or changes story progress | Not yet |
| NPC inspector | Choose a person and inspect, freeze, copy, scare or anger them | Not yet |

Good to know:
- Bullets take off arms and legs only if you also have the separate mod **Full-Body Dismemberment**. Without it, the game
  itself only lets bullets take off heads. UNBOUND works without it.
- Parts come off once your partner is down, not while they still stand. In a vehicle they are knocked out, without gore.
- The medics don't carry the body: it disappears when they have finished with it.
- The game marks some people as not to be fought. UNBOUND lifts that only for models it knows to be adults, so children, and people it cannot tell about, stay protected.
- UNBOUND has its own memory file and does not write into your game saves. But the game saves by itself, and what you do in
  the game can end up in those saves. Keep a manual save from before you start.

## What you need

- GTA VI running on PC, game build **1.0.2.1**. On any other build UNBOUND stays off and tells you so.
- A launcher that loads mods from a mods folder. Only tested with Larp More Better 0.7.0-hotfix2.
- ViceHook 0.17.0 or newer, and ViceMenu for the in-game settings. Both are in the download.

No game files are included.

## Install

1. Download `UNBOUND-0.6.9-dev.zip` from [Releases](https://github.com/m3ll0wSm0ke/UNBOUND/releases) and unpack it.
2. Close the game and back up your saves.
3. Open your launcher's mods folder. In Larp More Better it is `bin\mods` inside the launcher's folder.
4. Copy `UNBOUND.asi` from the download's `mods` folder into it.
5. Copy `ViceHook.dll` and `ViceMenu.asi` too, but **only if you don't have them yet or yours are older than 0.17.0**. Never
   replace newer ones.
6. Start the game and load your story. A message says "UNBOUND 0.6.9-dev loaded".

## Settings

Press **F4** (controller: RB + d-pad right) to open ViceMenu, then **Plugins > UNBOUND**. If another mod also uses F4 (for
noclip, say), use the controller buttons or change one of the two keys.
You can also edit `UNBOUND\UNBOUND.ini` in the mods folder. It is made the first time you play.

## Update

Close the game and replace `UNBOUND.asi`. Your settings stay.

## Remove

Close the game, then delete `UNBOUND.asi` and the `UNBOUND` folder. Leave ViceHook and ViceMenu if other mods use them.

## Something went wrong?

- **No message at the start:** `UNBOUND.asi` and `ViceHook.dll` must be in the same mods folder, the one your launcher uses.
- **"UNBOUND is off":** the message says why, usually the game build.
- **The game doesn't start or crashes:** set `engine_level=0` in `UNBOUND\UNBOUND.ini`. If that file isn't there, remove
  `UNBOUND.asi`.
- **Anything else:** say what you were doing, and send `UNBOUND\logs\unbound.log`.

Story mode only. Do not use it in multiplayer.

## Building it yourself

You need Windows and the Visual Studio 2022 Build Tools (C++), in the default folder. Run `build_unbound.cmd`. It runs the
offline tests first, stops if one fails, and then makes `build\unbound\UNBOUND.asi`.

## Licence and credits

UNBOUND is free software under the GNU GPL, version 3 or later: see `LICENSE`. The source code is at
https://github.com/m3ll0wSm0ke/UNBOUND

- The engine part is adapted from **Classic Mode** of [BBC Mods](https://github.com/fxceless/bbc-mods) by fxceless
  (GPL-3.0-or-later).
- **ViceHook** and **ViceMenu** by [0x000NULL](https://github.com/0x000NULL/vicehook) (MIT).
- The list of adult models is made from the model names in [Kerosene](https://github.com/ACDevkit/Kerosene) (MIT).
- Native names from the GTA VI NativeDB of ScriptHook VI (CC BY 4.0).

Details are in `THIRD_PARTY.md`. Not affiliated with Rockstar Games or Take-Two.
