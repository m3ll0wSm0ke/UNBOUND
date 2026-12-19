# Third-party code in UNBOUND

- `src/unbound/engine.cpp`: adapted from Classic Mode of BBC Mods (https://github.com/fxceless/bbc-mods), GPL-3.0-or-later. See LICENSE.
- `sdk/`: the ViceHook 0.17.0 SDK. `sdk/inc/natives.h` is made from the GTA VI NativeDB of ScriptHook VI (CC BY 4.0). See `sdk/LICENSE` and `sdk/NOTICE.md`.
- The download also holds the unchanged `ViceHook.dll` and `ViceMenu.asi` of ViceHook 0.17.0, with their licence and notices.
- `src/unbound/adults.h`: keys made by `tools/gen_adults.py` from the people model names in Kerosene
  (https://github.com/ACDevkit/Kerosene), MIT, Copyright (c) 2026 ACDevkit and the Kerosene contributors. The licence text is the one below.
- `src/unbound/clock.cpp`: the story runner's layout is from ViceHook (https://github.com/0x000NULL/vicehook), under this licence:

MIT License

Copyright (c) 2026 Ethan Aldrich

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

- Hospital positions in `src/unbound/ambulance.cpp`: from "GTA VI Landmarks Data" by gtadb.org and contributors (https://map.gtadb.org),
  CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/), by way of Kerosene; changed: only six x/y positions kept.
