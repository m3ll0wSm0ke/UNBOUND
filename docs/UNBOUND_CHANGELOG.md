# UNBOUND changelog

## 0.6.10-dev (2026-12-18), test version
From the owner's video of the ambulance in 0.6.8-dev. Not played yet.
- Changed: the medics bring a stretcher (the game's own gurney). The body is laid on it, without weight so that it does not fold over.
- Fixed: the medics walked to the front of the ambulance and stood there. They now go round it to the back doors, push the stretcher in
  over two seconds, shut the doors and drive off.
- Fixed: an ambulance that falls through ground that is not loaded yet is noticed and put on the road. It also starts closer by.
- Changed: if a medic is attacked while the body is being loaded, the body stays gone instead of dropping out.

## 0.6.9-dev (2026-12-18), test version
From the owner's run of 0.6.8-dev. The fixes have not been played yet.
- Fixed: no limbs or head came off Jason or Lucia. The game's gore code skips characters with certain markers and asks once more
  before a part comes off. Both are now answered for the partner's dead body only. Arms and legs still need Full-Body Dismemberment.
- Fixed: WASTED after killing the partner with one shot. "Cannot die" was taken to be on when only one part of it was set.
- Fixed: the ambulance was called off 3 to 10 seconds after it set out, because a medic's health number changed. Now a medic must be
  dead or badly hurt. Roads passed by are remembered for when the game finds none, and a stuck ambulance is moved after 75 seconds at most.
- Changed: Zach at the motel can be killed.

## 0.6.8-dev (2026-12-18), test version
Not played yet.
- New: a medic picks up the dead partner, carries the body to the ambulance and lays it in the back; the doors shut and it drives
  towards the nearest hospital. It is the same body, so lost limbs stay lost. There is no lifting animation: the body is attached.
- Changed: an ambulance that drives the wrong way is put on the spot after 10 seconds instead of 45, if nobody is looking.
- Changed: 42 more story people whose job or family role shows they are adults can be killed. Children stay protected.

## 0.6.7-dev (2026-12-18), test version
From the owner's run of 0.6.6-dev. The fixes have not been played yet.
- Worked in 0.6.6-dev: when a swap to a partner in hospital got through, control was handed back every time.
- Fixed: the people at the Starlet Motel could not be shot. They carry the game's "non-combatant" mark, and 0.6.6-dev did not know
  them as adults. Linda, Danny, Chester and Wyman have jobs there or in town and are now on the list. Zach stays protected.
- Fixed: the ambulance was called but found no usable stretch of road. It now takes a road in plain view if it must, and if there is
  none it stands close by and the medics walk. The log says what it found.
- Fixed: a head shot was not recognised. Bones go by the hash of their name in this game.
- Fixed: the hook that refuses the walking-speed cap did not go in. The cap is now lifted right after it is set.
- Fixed: the inspector put copies in the wrong spot beside a person (headings are radians).

## 0.6.6-dev (2026-12-18), test version. Nothing in it has been played yet
- New (requested): calm places such as the strip club. It goes by the rules the game puts on a place, so it covers every place
  of that kind (`places.cpp`). Two switches: "Run and sprint there", "People there notice and can be killed".
  - The game's walking-speed cap on the player is refused there, and sprint is no longer blocked.
  - When the player shoots or hurts someone, people within 30 m stop ignoring events. Who has not reacted a second later is
    sent running. It is put back on leaving.
  - People with the game's "non-combatant" mark can be killed there when their model is a known adult (951 models, by name).
    Everyone else with that mark stays protected.
- New (requested): an ambulance with two medics fetches the partner (`ambulance.cpp`, switch in the menu). It starts out of
  sight. When it cannot come or is attacked, the body goes as before. The medics do not carry it.
- New (requested): no swapping to a partner in hospital. The swap buttons read as not pressed for the game's scripts. If a swap
  gets through all the same, control is handed back and the stay goes on. Until now the stay ended early.
- New (requested): the double takes the player's last shots (10 seconds, six at most) in the same places, so the same parts can
  come off. A head shot puts the partner down at once.
- The double and the medics are no longer treated as ordinary people by the other parts of the mod.

## 0.6.5-dev (2026-12-18), test version
- Fixed (to be confirmed in game): the partner's body could not be shot at. While the real partner is in hospital their
  protection is back on, and it covered the double too. The engine part now knows which person is the double and leaves it
  open to the player. The real partner stays protected, and shots at the body do not count as hits on them.
- Fixed (to be confirmed in game): the partner went on talking after "dying". The real one is alive and only hidden; now they
  and the double are silent during the stay, and the partner's voice is put back as it was afterwards.

## 0.6.4-dev (2026-12-18), test version
- Fixed: trying to swap to a partner in hospital left the player unable to move until the time was up. The swap waited for a
  "ready" that UNBOUND held back. Now the game hears that the partner is busy, which should make it give up at once. If a
  swap starts all the same, the stay ends early, so nobody gets stuck.

## 0.6.3-dev (2026-12-18), first public test version
- New (requested): a killed partner looks dead and takes the game's gore. A
  double in the same clothes is made hidden at the player's first hit; when the partner goes down it takes their place and
  really dies, with DisableHeadGore (245) and DisableLimbGore (246) off. The real partner is healed and hidden, and keeps
  their limbs. The body goes once the player is 40 m away and not looking, or when the stay ends.
- Without a double (in a vehicle, or the game refuses it) the partner is knocked out as in 0.6.2-dev.
- Limbs coming off to bullets needs the separate mod Full-Body Dismemberment; not a dependency.

## 0.6.2-dev (2026-12-18), installed for testing, not released
- New (requested): the partner is knocked out instead of killed, is taken to hospital, and swapping is off until they
  have healed (`hospital.cpp`; 3 minutes, "Time in hospital" in the menu, `hospital_minutes`). The game's own "cannot die"
  lock stays on them, so the scripts' death sequence should never start. A mission, a load or the off switch ends the stay at
  once. The body is only hidden; nothing is written to the save. With the setting off, the partner can die as before.
- Changed: finding the story. The story program's address is taken from the running script, not assumed. When it still is not
  found, the slow check runs every two minutes or when a mission flag changes (was every 15 s), and the log says what is missing.

## 0.6.1-dev (2026-12-18), installed for testing, not released
- Fixed: the stutter UNBOUND caused. Asking ViceHook whether a mission runs froze the game for about 0.24 s, once a second.
  A thread of our own now finds the story (`clock.cpp`) and the game's thread reads one byte.
- Fixed: story characters were never seen. ViceHook's list of all people fails in this build; the game's own list of people
  nearby is used (`nearby.h`). So deaths were never recorded before this version.
- New, cause not proven yet: no WASTED screen when the partner dies (`cover.cpp`, setting `partner_no_wasted`). In free roam,
  the game's scripts hear that the dead partner is alive. A dead partner is revived when a mission starts. The log shows
  which script calls come with a death.

## 0.6.0-dev (2026-12-18), installed for testing, not released
- New: the engine level (`engine.cpp`), 49 hooks on the game's own weapon, area, aim, friend and damage checks. Adapted from
  Classic Mode of BBC Mods (GPL-3.0). Only in free roam. UNBOUND itself is GPL-3.0-or-later from this version on.
- Someone's protection is lifted only when the player goes for them, and given back after 10 seconds without an attack,
  in missions, and when switched off.
- The partner can stay in the player's group: "Standard" is the default now. "Maximum" adds the older script method.
- Two more script flags that block weapons (580, 650) are handled.
- `engine_level=0` in `UNBOUND.ini` leaves the engine alone, in case the game does not start.

## 0.5.0-dev (2026-12-18), installed for testing, not released
- New: weapons in restricted places, protected story characters can die, first version of mission recovery, records of
  attacks and deaths, NPC inspector with copies. Each has its own switch.
- Everything is on from the start, and choices are saved.
- Companion unlock: also the player's targeting and interaction lists and the targetability setting.
- "Report: why can't I use a weapon here?" writes the state of the player to the log.

## 0.4.0-dev (2026-12-18), installed for testing, not released
- Companion unlock rebuilt around named flags and the ally interaction mode. Modes: Off, Standard, Maximum.
- Logs the game's own friend test before and after, and what the player's attacks do. Button that takes 10 health.
- 0.3.1-dev was installed for a short while and never run.

## 0.3.0-dev (2026-12-18), installed for testing, not released
- Trial: unlock attacks on the companion lead (Jason or Lucia) in three levels. Off at every start, off in missions, original values put back.

## 0.2.0-dev (2026-12-18), not installed, not released
- Core framework (Milestone 2): compatibility gate, settings file, menu page, log, versioned state file with checksum and three backups.
- No gameplay features. The plugin calls no game natives.

## Probe 0.1.0 (2026-12-18), installed for the audit
- Read-only recorder. Not part of the mod.
