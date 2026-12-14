# Carmelita for Sly 2

**Randyadr · Standard 0.155.5 · Windows x64 · SafeHouse 0.4.165 baseline**

Play as Inspector Carmelita Fox in Sly 2. Choose an outfit and hairstyle, switch rope walks, and call in Interpol officers or the Cooper Gang for backup. Press **F9** in game to customize the mod.

## For SafeHouse maintainers

The proposed integration adds a **Play as Carmelita** option alongside regular Sly 2 play when the player has installed the mod. The launcher can pass the selected extraction and user folders directly to the mod. The existing wrapper handles profile discovery, runtime checks and game startup.

Start with the [integration guide](integration/README.md) and [release manifest](integration/release.json). This is an independent mod project. Upstream integration is pending.

| Area | Where to look |
| --- | --- |
| Launch, arguments and process lifetime | [launch.c](launcher/launch.c) |
| Install layout and profiles | [bin_layout.h](launcher/bin_layout.h) and [discover.h](launcher/discover.h) |
| Runtime and payload validation | [runtime.h](launcher/runtime.h) and [integrity.h](launcher/integrity.h) |
| Gameplay, movement, outfits and backup | [Source/police](Source/police) |
| Player setup and controls | [install.txt](install.txt) |

## For players

Use the **0.155.5 Standard player ZIP**. Run Sly 2 in [SafeHouse](https://github.com/FridiNaTor1/SafeHouse) once with your own game data. Close both programs, then merge the ZIP's `bin` folder and `Carmelita.exe` into the SafeHouse folder containing `bin` and `data`. Open that top-level `Carmelita.exe`. Hold Shift while opening it to pick different folders.

GitHub's **Download ZIP** contains developer source only. It omits executables, extracted game files, audio banks, models and other local build inputs.

## Build and test the launcher

On Debian x86-64, use Python 3.12, GCC/G++ 14, GNU binutils with i386pep support, libLLVM-19.so and OpenSSL development headers. Run from the repository root.

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements.txt
python3 build.py
python3 tests/run.py
python3 tests/launcher_image.py
python3 integration/test_verify.py
```

This builds `build/Carmelita.exe` with version information. Without local icon data the resulting executable has a different digest from the distributed launcher. The host and emulation tests simulate Windows services. A Windows playtest is still needed to confirm an upstream integration.

## Rebuilding gameplay changes

The gameplay update targets a specific prior Standard build. Developers with the matching local developer archive can restore the omitted inputs with the command below. It verifies the archive and file hashes and refuses to overwrite differing files.

```sh
python3 tools/restore_inputs.py /path/to/Carmelita_0.155.5_Source_and_Tests.zip
```

See [local-inputs.json](local-inputs.json) for the exact inputs and the [original build notes](README.txt) for the 0.153.2 Standard FULL prerequisite, build sequence and regression tests. The public checkout alone builds the launcher. The complete mod also needs those local inputs and the earlier release. This repository contains no full PC port source.

## Credits

Mod by **Randyadr**. Thanks to the SafeHouse developers. Original Sly Cooper games and characters by Sucker Punch Productions and Sony Computer Entertainment. See [credits and notices](Carmelita_Credits_and_Notices.txt) for the player package's acknowledgments and third-party terms. Contact the author about incorporating mod code upstream.
