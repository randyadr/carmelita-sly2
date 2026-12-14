# SafeHouse launcher integration

## Proposed Sly 2 action

Offer **Play as Carmelita** on Windows x64 for an installed Standard release. Keep the regular Play action available. The mod targets SafeHouse 0.4.165. Validate newer runtimes before advertising compatibility.

[release.json](release.json) describes this project's published package layout for review. SafeHouse does not need to parse it. Paths are relative to the selected installation root. All hashes use SHA-256.

1. Confirm that the player has installed Sly 2. Look for the stock marker and the five files under `required`. Only the top-level launcher is needed for this action. The other two copies are for older shortcuts.
2. Validate the selected release at installation or update. For an incomplete install, direct the player to re-extract the full mod ZIP at the root. Never replace the stock executable or the shared DLLs.
3. On the player's request, start the absolute path to `Carmelita.exe` with the SafeHouse root as its working directory and no arguments. Use the platform process API directly. Pass any overrides through a private copy of the child environment.
4. Monitor that process until it exits. The wrapper starts `bin/Carmelita-Game.exe`, waits for it and reports startup or game errors. Folder selection may be canceled with exit code zero, so a zero exit alone does not prove that gameplay started.

### Optional child environment

| Variable | Value |
| --- | --- |
| `CARMELITA_LAUNCH_DATA` | Absolute path to the selected Sly 2 extraction containing `extraction_manifest.json` |
| `CARMELITA_LAUNCH_USER` | Existing Sly 2 user directory or the existing `Carmelita-Profile` folder |
| `CARMELITA_LAUNCH_LANG` | Existing language directory for this installation |
| `CARMELITA_LAUNCH_HD` | Existing texture pack directory when explicitly selected |

Omit overrides to use saved settings and discovery. Invalid explicit paths can stop startup. The wrapper remembers the selected data, user and language directories in `bin/Carmelita-Launch.ini`. Hold Shift without data or user overrides to reselect those folders. Keep the player's profile, settings, and saves during upgrades. Game output goes to `bin/Carmelita_LastLaunch.log` when available.

### Validate an installation

Use Python 3.11 or later. Both commands are read-only. The ZIP check verifies the entire archive and all nine members. The root check verifies the stock marker's presence and the five required mod files against the distributed release. The wrapper performs its own runtime checks at launch.

```powershell
python integration/verify.py --zip "C:\Downloads\Carmelita_Sly2_0.155.5_GameBanana_Randyadr.zip"
python integration/verify.py --root "C:\Games\SafeHouse"
```

### Windows acceptance checks

- A stock installation still starts Sly 2 normally and offers no working mod action.
- A complete installation opens Carmelita using the chosen extraction and profile, including paths with spaces.
- Switch profiles, quit and relaunch. Confirm the chosen profile's hairstyle persists and stock saves remain intact.
- Remove a required mod file in a test copy. Confirm the launcher offers repair guidance and stock Play still works.
- Cancel the folder picker or close the game. Confirm the launcher returns to idle.
