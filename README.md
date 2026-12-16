# Mega Man Battle Network 3 Blue

This private Windows port uses the US Blue cartridge, revision 0 (A3XE).
Open **MegaManBattleNetwork3BlueRecomp.exe**, choose your original game image,
and press **Play**. A raw `.gba` file works in every build. Builds with archive
support can also open a ZIP containing that image.

In-game progress lives in `MMBN3Blue.sav` beside the game configuration.
Keep a backup before importing a 32 KiB save. The original game image is
read-only. You can change input recording under **Mods → Gameplay Diagnostics**.

## Optional content

All four **Extras** switches start off. They use the regular save. Before
writing changes to an existing save, the game makes a one-time backup
alongside it, normally `MMBN3Blue.sav.bak`. Turning a switch off keeps your
progress. Restoring the backup manually would roll back later progress.

- **Ground Style** can be earned through Style Change alongside Shadow.
  If you turn it off while training Ground, **Play** asks before ending
  that training. Choose **Cancel** to go back and re-enable the mod, or
  **Continue and Play** to keep the style and start looking for another.
  Save in-game to keep that change. Collected chips stay yours.
- **MistMan follow-up** lets you challenge MistMan at the DNN battle console
  after defeating BowlMan. Select BowlMan for the original rematches.
- **Grant all White chips** adds the four MistMan chips and the five White
  Giga Chips. **Grant all event chips** adds BassGS X and Punk P separately.
  Grants use your collection record. Enter the field and save in-game.

## Developer build

Start with the repository's pinned submodules and the Windows MinGW tools
described in [the shared build guide](gbarecomp/docs/SHARED_BUILD.md).
Use Python 3.11 or later. Supply the original `.gba` as the build input.

```powershell
git submodule update --init --recursive
python gbarecomp/tools/build_game.py --project-root . --target MegaManBattleNetwork3BlueRecomp --rom $rom --build-dir $build --profile release --execution-profile hle --jobs 8
```

For archive input, follow [the engine's libarchive recipe](gbarecomp/docs/ROM_IMPORT.md)
and add `--cmake-arg=-DGBARECOMP_ROM_ARCHIVES=ON` and the dependency paths
to the build command. Use the shared `gbarecomp/tools/consumer_package.py`
with `--project-root . --build-dir $build --variant usa` for the Windows archive.
The game image and generated sources stay outside the repository.
