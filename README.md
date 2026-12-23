# Project Oracion Seis Recompiled

<a href="https://recomplauncher.com/game/project-oracion-seis-recompiled"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

A feature-complete native Windows x64 port of **Pokémon Omega Ruby and Alpha Sapphire**, created in my free time out of boredom.

> **Credits & Disclaimer:** I did not build the underlying recompilation engine myself — this project is completely based on the [**XY Project**](https://github.com/pedroedilbertocruz-maker) runtime and ARM-to-C recompiler created by **Kimiroto**. All credit for the core 3DS static recompilation goes to the original *XY Project* author and contributors.

## Key Features (Configurable in Launcher & In-Game Settings)
* **True 1–721 Full-Dex Randomizer:** Unlike traditional 1:1 static randomizers, every wild encounter, starter (including dynamic localized dialogue updates), gift Pokémon, static battle, and trainer party member is rolled fresh from all **721 National Pokédex species** — complete with a built-in **Generate New Seed** option.
* **Built-in Hardcore Nuzlocke Mode:** Enforces true permadeath (`0 HP` stays retired), strict one-encounter-per-area rules (including Dupes & Shiny clauses), scaled opponent rosters (2× Pokémon for regular trainers, full 6-Pokémon teams for rivals, Team Magma/Aqua, Gym Leaders, Elite Four & Champion), a starter kit, and an automatic save wipe on total defeat.
* **Story-Milestone Level Cap:** Automatically caps Pokémon experience across 17 story milestones up to Champion Steven (`Lv. 59`, unlocked after victory).

*(All randomizer and challenge modes are optional, `Off` by default, and can be toggled individually in the settings.)*

---

## Quick Start

Open **Project Oracion Seis Recompiled.exe** and select a decrypted cartridge image. Keep the image accessible while playing. The first launch extracts the executable and modules, recompiles them and links a native game executable. Subsequent launches use the local build. Starting or restarting the game leaves the opening, title screen and language confirmation under player control. The launcher, compiler, Python and SDL2 are included in this folder.

| Edition | Accepted program IDs | Theme |
| --- | --- | --- |
| Omega Ruby | 000400000011C400, 000400000011C600 | Red |
| Alpha Sapphire | 000400000011C500, 000400000011C700 | Blue |

On DualSense, L2 and R2 send 3DS L and R. Press R1 to toggle 2× speed. Press it again for normal speed. L1 is unbound.

Each edition stores its game binary, jogo.log, save and backups under jogos/<program-id>/. Build products contain code derived from the selected cartridge. Keep these local.

### Setup without a window

`"Project Oracion Seis Recompiled.exe" --prepare --game=<path>` builds the game from your copy without opening the launcher and prints `progress <0-1> <text>` lines. `--game=<path>` alone starts a game that is already built. Press Esc in the game to open its menu. When `RECOMPLAUNCHER_DATA` names a folder, everything the game writes goes there: `jogos/`, `opcoes.txt`, `mods/`, `texturas/`, `capturas/` and the logs.

For a ten-second boot check, run this from PowerShell in this folder and inspect jogo.log for frame progression and runtime errors.

```powershell
.\ferramentas\python\python.exe tools/jogar.py "D:\Games\game.cci" --sem-menu --smoke-test
```

The launcher uses the template's 30 FPS configuration. The original XY manual describes upstream features, including optional game-specific modifications that have not been verified for ORAS.

## Optional ORAS gameplay modes

Open **Gameplay settings** in the launcher or **Settings** in the in-game menu. Randomizer, Nuzlocke Mode and Level Cap each have an independent On/Off setting. The following features target Omega Ruby `000400000011C400` and Alpha Sapphire `000400000011C500`.

### Randomizer with persistent seed generator

Switch **Randomizer** on to generate the first numeric Seed ID. **Generate New Seed** shows the stored ID and is available while Randomizer is on. Turning the mode off and on, closing the launcher, and restarting the game all preserve `randomizer_seed` in `opcoes.txt`. The **Show FPS** setting controls the entire top-right badge, including the active seed, Nuzlocke status and level limit. Save your progress and choose **Restart Game** to use a newly generated seed.

Each wild battle draws from all 721 National Pokédex species using the active seed and encounter index. An immediate repeat gets one reroll among the other 720 species. Wild opponents keep their encounter levels and shiny status. Keep the trainer- and seed-specific `wild-*.dat` with the save to resume the same sequence.

Opening starter selection rolls three distinct choices from National Pokédex numbers 1–721. Professor Birch’s gift and nickname dialogs use the chosen starter’s localized species name. Field gifts roll when constructed, and static battles use the encounter draw. Each trainer battle rolls each opposing party member separately, keeping each slot’s level. Randomizer alone keeps the original party size. With Nuzlocke also on, every slot in the scaled party gets a fresh draw from all 721 species. Re-entering or resetting gives a fresh draw even with the same Seed ID. Field pickups and field TMs still use the stored seed.

### Hardcore Nuzlocke

A fainted party member stays retired, including after reloading or healing. On the field, the runtime moves retired members into available PC slots. A full PC or a party down to its last member leaves the retired Pokémon in the party at zero HP.

**A total wipe deletes the active save.** A surviving, unretired Pokémon in any of the 31 PC boxes keeps the run alive. Eggs cannot battle. On a total wipe, a black screen shows a centered white notice in the selected game language for about 3.5 seconds. The runtime removes the run records and exits before the Pokémon Center warp. The launcher recursively deletes `save/savedata/` and removes the sibling `save/savedata.formato` before restarting. An interrupted wipe resumes on the next launch. The game cold-starts at language selection. If Randomizer is on, the new run gets a different Seed ID in `opcoes.txt`. Ordinary restarts preserve the seed. Existing backup archives remain available.

**Hardcore Nuzlocke trainer team scaling.** The opening Route 103 rival keeps one Pokémon. Later rivals, Team Magma and Team Aqua grunts, admins and bosses, all eight Gym Leaders, every Elite Four member, and Champion Steven field six Pokémon. Added slots copy the trainer’s highest-level Pokémon. Regular route and field trainers double their original party size, up to six, with added slots copying members of the original lineup in order.

Route tracking begins with the first Poké Ball acquisition and stays active after you spend your last ball. In each tracked wild battle, the **Dupes Clause** gives you a free reroll if every opponent belongs to an evolution line already in your party or any PC box. This includes branched evolutions and retired Pokémon. Ownership is checked before a catch. Unhatched eggs are excluded. The first eligible battle consumes the zone whether you catch, defeat or flee from the opponent. Trainer battles leave the encounter available. On a return visit, selecting a Poké Ball against an ordinary wild Pokémon shows a localized notice and cancels the selection. The Shiny Clause lets you throw a ball at a shiny target even in a used zone. When moving a save, copy both trainer-specific files, `nuzlocke-*.dat` (retirements) and `nuzlocke-*.dat.zones` (encounters). The three-healing-item limit and trainer item mirroring are still unimplemented.

### Starter kit

With Nuzlocke or Randomizer active, the kit unlocks when the Bag’s ordinary Poké Ball count first rises from zero. Any source or quantity can trigger it, including the Route 103 rival gift. On field load, either mode marks the Oldale Town (Rosaltstadt) Mart tour complete in the save, regardless of Bag contents. The clerk skips the walk and the ten-Potion gift. With both modes off, an unfinished tour plays normally. Picking a starter leaves the Bag alone. The kit contains **30 Poké Balls, 15 Potions and 999 Rare Candies**. The candies stay at 999 on use while either mode is active. Level Cap still controls whether a candy can raise a Pokémon’s level. Keep `starter-kit-*.dat` with the save when moving a run.

### Level Cap

With **Show FPS** enabled, the HUD displays the active level cap. Story progress sets the cap in normal, randomized and Nuzlocke runs. Battle XP, including multiplied XP and Exp. Share awards, stops at the current limit for each Pokémon’s growth curve. Rare Candies can raise a Pokémon to the cap. Pokémon already above the cap keep their level.

| Upcoming milestone | Cap | Upcoming milestone | Cap |
| --- | ---: | --- | ---: |
| Route 103 rival | 5 | Norman | 30 |
| Petalburg Woods grunt | 9 | Weather Institute / Route 119 rival | 33 |
| Roxanne | 14 | Winona | 35 |
| Brawly | 16 | Mt. Pyre / team hideout | 39 |
| Oceanic Museum | 17 | Seventh Gym / Seafloor Cavern | 45 |
| Route 110 rival | 20 | Wallace | 46 |
| Wattson | 21 | Victory Road Wally | 48 |
| Mt. Chimney boss | 27 | Elite Four and Steven | 59 |
| Flannery | 28 | After Steven | Unlocked |

## Credits and sources

**XY Project was created by [Kimiroto](https://github.com/pedroedilbertocruz-maker).**

### Third-party code included

| Component | Use | License |
|---|---|---|
| [Azahar](https://github.com/azahar-emu/azahar) / [Citra](https://github.com/citra-emu/citra) audio core (`runtime/audio/`) | High-level DSP emulation (voices, mixing, filters, ADPCM/PCM) | GPL-2.0-or-later |
| [faad2](https://github.com/knik0/faad2) (`runtime/faad2/`) | AAC music decoding | GPL-2.0-or-later |
| [stb_image / stb_image_write](https://github.com/nothings/stb) | PNG/JPEG loading, PNG screenshots | Public domain / MIT |
| [CityHash](https://github.com/google/cityhash) (in `runtime/texpack.c`) | Texture hashes compatible with Citra packs | MIT |
| [Vulkan headers](https://github.com/KhronosGroup/Vulkan-Headers) (`runtime/vulkan/`) | Vulkan API | Apache-2.0 / MIT |

### Windows toolchain

| Component | Use | License |
|---|---|---|
| [SDL2](https://github.com/libsdl-org/SDL) | Window, input, audio | zlib |
| [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) | Community controller mappings | zlib |
| [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) | C/C++ compiler on Windows | Apache-2.0 with LLVM exceptions |
| Python embeddable | Build scripts on Windows | PSF |

Fonts (rendered into bitmaps in runtime/fonte_menu.h and runtime/fonte_aviso.h)


Font	Use	License
Inter (Rasmus Andersson)	Menu and launcher text	SIL Open Font License 1.1
Noto Sans CJK JP	Japanese text	SIL Open Font License 1.1
DejaVu Sans Bold	On-screen notices	DejaVu Fonts License (Bitstream Vera derivative)


Documentation and references

• 3DBrew — the community wiki documenting the 3DS hardware, file formats (NCSD, NCCH, ExeFS, RomFS, CRO), system calls and services. Most of the HLE kernel and services follow it.
• Azahar / Citra — reference for service behavior and the PICA200 GPU, the custom texture pack format and hash, and the default keyboard layout.
• ARM Architecture Reference Manual (ARMv6, VFPv2, Thumb) — instruction semantics for the recompiler.

Inspiration

• N64Recomp and Zelda64Recomp (Mr-Wiseguy and contributors) showed that static recompilation of a whole console game into a native PC port, with an HLE layer around it, is practical. XY Project applies the same idea to the 3DS.
• The Citra/Azahar projects, whose open work made understanding the 3DS possible at all.

Tested On (Developer System Specs)

• OS: Windows 11 (64-bit)
• CPU: AMD Ryzen 9 7950X3D
• RAM: 32 GB Corsair Vengeance DDR5-6000 MT/s
• GPU: AMD Radeon RX 9070 XT

License

Copyright © 2026 Kimiroto.
The project's own code is released under the GNU General Public License v2.0 or later (see LICENSE), because it includes GPL components (Azahar/Citra audio core, faad2). Third-party components keep their own licenses listed above.
