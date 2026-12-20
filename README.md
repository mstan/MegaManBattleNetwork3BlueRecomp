# Mega Man Battle Network 3 Blue Recompiled

> [!WARNING]
> **Early preview — playtesters wanted**
>
> This game boots and appears to run well, but hasn’t been fully tested from start to finish.
>
> Build from source or [join RAID](https://discord.gg/Ad9BwSzctP) to request a playtest build.

Explore ACDC Town with more of the streets in view, jack into the Internet and take on viruses on the original battle grid. Optional Extras bring selected White and event content into Blue.

| ACDC Town | Lan’s classroom |
|:---:|:---:|
| ![ACDC Town](docs/screenshots/town.png) | ![Lan’s classroom](docs/screenshots/classroom.png) |

| Exploring the Internet | Virus battle |
|:---:|:---:|
| ![Exploring the Internet](docs/screenshots/internet.png) | ![Virus battle](docs/screenshots/battle.png) |

## Features

| Available | Feature | What it adds |
|:---:|---|---|
| ☑ | **Widescreen** | See more of the field and Internet in wide or tall windows. Battles stay centered. |
| ☑ | **Ground Style** | Earn Ground alongside Shadow through Style Change. |
| ☑ | **MistMan** | Challenge MistMan at the DNN console after defeating BowlMan. |
| ☑ | **Chip collections** | Enable White chips and event chips independently. |

## Getting started

Build from source with your own game image. Use Git, Python 3.11 or later, CMake, Ninja and MinGW-w64 GCC/G++ on Windows. Keep the checkout and build folder on a non-system drive.

Clone with submodules, then replace the example paths with your own.

```sh
git clone --recurse-submodules https://github.com/mstan/MegaManBattleNetwork3BlueRecomp.git
cd MegaManBattleNetwork3BlueRecomp
python gbarecomp/tools/build_game.py --project-root . --target MegaManBattleNetwork3BlueRecomp --rom "../game.gba" --build-dir ../build-MegaManBattleNetwork3BlueRecomp --profile release --jobs 8
```

Open **MegaManBattleNetwork3BlueRecomp.exe**, select the same game image and press **Play**.

### Which ROM?

US Mega Man Battle Network 3 Blue, revision 0 (`A3XE`). The SHA-1 is `3d21905b6e860d39a00ba643779776de4c73c411`.

In-game progress lives in `MMBN3Blue.sav` beside the game configuration.
Keep a backup before importing a 32 KiB save. The original game image is
read-only. You can change input recording under **Mods → Gameplay Diagnostics**.

### Using Extras

All four **Extras** switches start off. They use the regular save. Before
writing changes to an existing save, the game makes a one-time backup
alongside it, normally `MMBN3Blue.sav.bak`. Turning a switch off keeps your
progress. Restoring the backup manually would roll back later progress.

- **Ground Style** can be earned through Style Change alongside Shadow.
  If you turn it off while training Ground, **Play** asks before ending
  that training. Choose **Cancel** to go back and re-enable the mod, or
  **Continue** to keep the style and start looking for another.
  Save in-game to keep that change. Collected chips stay yours.
- **MistMan follow-up** lets you challenge MistMan at the DNN battle console
  after defeating BowlMan. Select BowlMan for the original rematches.
- **Grant all White chips** adds the four MistMan chips and the five White
  Giga Chips. **Grant all event chips** adds BassGS X and Punk P separately.
  Grants use your collection record. Enter the field and save in-game.

## Controls

Use the arrow keys to move, **X / Z** for A / B, **C / V** for L / R and **Enter / Right Shift** for Start / Select. Change bindings in **Controls**.

## Reporting problems

[Open an issue](https://github.com/mstan/MegaManBattleNetwork3BlueRecomp/issues) with the commit you built, operating system, active mods and steps to reproduce the problem. Include where you were in the game, what you expected and what happened. Please leave game images and firmware out of attachments.

<details>
<summary>Build details and references</summary>

The pinned engine describes the [shared build process](https://github.com/mstan/gbarecomp/blob/d9c51c42d696b36479aedd242ed6f15dc48a5ff1/docs/SHARED_BUILD.md). A raw `.gba` works without archive support.

For ZIP input, follow [the engine's libarchive recipe](https://github.com/mstan/gbarecomp/blob/d9c51c42d696b36479aedd242ed6f15dc48a5ff1/docs/ROM_IMPORT.md)
and add `--cmake-arg=-DGBARECOMP_ROM_ARCHIVES=ON` and the dependency paths
to the build command.

</details>

## License

The [GBA engine](https://github.com/mstan/gbarecomp) is licensed separately under PolyForm Noncommercial 1.0.0. Third-party components retain their own licenses. Game images and game data belong to their respective rights holders and are excluded from the source distribution.

---

<p align="center">
  <sub><b>R.A.I.D. — Retro AI Development</b> · a Discord for AI-assisted retro reverse-engineering, decomp &amp; recomp</sub>
</p>

<p align="center">
  <a href="https://discord.gg/Ad9BwSzctP"><img src=".github/raid-discord.png" alt="Join the Retro AI Development (R.A.I.D.) Discord" width="200"></a>
</p>
