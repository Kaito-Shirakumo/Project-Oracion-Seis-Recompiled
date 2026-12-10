# Project Oracion Seis

Native Windows x64 port of Pokémon Omega Ruby and Alpha Sapphire, based on the XY Project runtime and ARM-to-C recompiler.

Open **Project Oracion Seis Recompiled.exe** and select a decrypted cartridge image. Keep the image accessible while playing. The first launch extracts the executable and modules, recompiles them and links a native game executable. Subsequent launches use the local build. The launcher, compiler, Python and SDL2 are included in this folder.

| Edition | Accepted program IDs | Theme |
| --- | --- | --- |
| Omega Ruby | 000400000011C400, 000400000011C600 | Red |
| Alpha Sapphire | 000400000011C500, 000400000011C700 | Blue |

On DualSense, L2 and R2 send 3DS L and R. Press R1 to toggle 2× speed. Press it again for normal speed. L1 is unbound.

Each edition stores its game binary, jogo.log, save and backups under jogos/<program-id>/. Build products contain code derived from the selected cartridge. Keep these local.

For a ten-second boot check, run this from PowerShell in this folder and inspect jogo.log for frame progression and runtime errors.

```powershell
.\ferramentas\python\python.exe tools/jogar.py "D:\Games\game.cci" --sem-menu --smoke-test
```

The launcher uses the template's 30 FPS configuration. The original XY manual describes upstream features, including optional game-specific modifications that have not been verified for ORAS.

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
| [Python embeddable](https://www.python.org/downloads/windows/) | Build scripts on Windows | PSF |

### Fonts (rendered into bitmaps in `runtime/fonte_menu.h` and `runtime/fonte_aviso.h`)

| Font | Use | License |
|---|---|---|
| [Inter](https://github.com/rsms/inter) (Rasmus Andersson) | Menu and launcher text | SIL Open Font License 1.1 |
| [Noto Sans CJK JP](https://github.com/notofonts/noto-cjk) | Japanese text | SIL Open Font License 1.1 |
| [DejaVu Sans Bold](https://dejavu-fonts.github.io/) | On-screen notices | DejaVu Fonts License (Bitstream Vera derivative) |

### Documentation and references

* [3DBrew](https://www.3dbrew.org/) — the community wiki documenting the 3DS hardware, file formats (NCSD, NCCH,
  ExeFS, RomFS, CRO), system calls and services. Most of the HLE kernel and services follow it.
* [Azahar](https://github.com/azahar-emu/azahar) / [Citra](https://github.com/citra-emu/citra) — reference for
  service behavior and the PICA200 GPU, the custom texture pack format and hash, and the default keyboard layout.
* ARM Architecture Reference Manual (ARMv6, VFPv2, Thumb) — instruction semantics for the recompiler.

### Inspiration

* [N64Recomp](https://github.com/N64Recomp/N64Recomp) and
  [Zelda64Recomp](https://github.com/Zelda64Recomp/Zelda64Recomp) (Mr-Wiseguy and contributors) showed that
  static recompilation of a whole console game into a native PC port, with an HLE layer around it, is practical.
  XY Project applies the same idea to the 3DS.
* The Citra/Azahar projects, whose open work made understanding the 3DS possible at all.

## License

Copyright © 2026 Kimiroto.

The project's own code is released under the **GNU General Public License v2.0 or later** (see [LICENSE](LICENSE)),
because it includes GPL components (Azahar/Citra audio core, faad2). Third-party components keep their own licenses
listed above. 

