<p align="center"><a href="README.md">Español</a> | <b>English</b></p>

<p align="center"><img src="docs/gondog/banner.webp" alt="Oot GonDog: Switch 2's Ocarina of Time, running on a Switch 1"></p>

<p align="center">
<a href="../../releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/sthifen/Oot-GonDog?label=version&color=7d1f14&labelColor=2c1d11&style=for-the-badge"></a>
<a href="../../releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/sthifen/Oot-GonDog/total?label=downloads&color=86541a&labelColor=2c1d11&style=for-the-badge"></a>
<a href="../../issues"><img alt="Issues" src="https://img.shields.io/github/issues/sthifen/Oot-GonDog?label=issues&color=3a2110&labelColor=2c1d11&style=for-the-badge"></a>
</p>

<p align="center"><b><a href="https://sthifen.github.io/Oot-GonDog/">Tutorial with animations and downloads</a></b></p>

<p align="center"><b><a href="../../releases/latest">Download</a> · <a href="#install">Install</a> · <a href="#graphics-quality-press--and--together">Quality: + and −</a> · <a href="#the-techniques">The techniques</a> · <a href="gondog/LEEME.md">For developers (Spanish)</a></b></p>

A game made for a console with roughly four times the graphics power and three times the RAM, running **natively** on a Switch 1. No streaming: the game code runs on your console. Made by sthifen and gonplop, built on [Ounce2NX](OUNCE2NX.md).

> [!IMPORTANT]
> This is an experiment, not a faithful reproduction. Vegetation, shadows, and fog are reduced, and frame rates drop when loading areas. You need **your own copy of the game** and your own shaders: none are included here.

> [!TIP]
> **Have a PC?** Use [GonDog for PC](#gondog-for-pc-faster): it is the fastest option, taking less than an hour on ours. **Only have the console?** You can also use [GonDog](#install) on the Switch, which takes around half an hour.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## How it runs

The current version is **202**. During gameplay on our console:

| Mode | FPS |
|---|---|
| Handheld, **Performance (Rendimiento)** quality | **27–30** |
| Handheld, **Adventure (Aventura)** quality, recommended | **26–29** |
| Handheld, **Extreme (Extremo)** quality | 15–20 |
| Docked, **TV (Tele)** quality | 27–30 in normal areas, measured on version 130 |

Measured with compressed textures and all fast shaders, the same ones [GonDog](#gondog-the-app) creates on your console. Without them, it may run much slower, and frame rates always drop when loading areas.

> [!WARNING]
> **The game raises clock speeds only while you play:** CPU to 1785 MHz, and GPU to 614 MHz in handheld mode or 921 MHz docked. This uses more battery and produces more heat. To disable it, delete the `cpu_mhz`, `gpu_mhz`, and `gpu_mhz_docked` lines from `game.ini`.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## What's new in 202

Everything that changed since the previous version, 130.

### Bug fixes

- **Shaking leaves, bushes, and vines,** both near and far.
- **Houses and shadows disappearing** at the edges of the screen.
- **Black plants, an almost black Link, and a white world** with sharp ground textures enabled: memory was running out during loading.
- **White and blue dots on columns** with Fast and Automatic resolution settings.
- **Pine trees and hedges appearing broken up close,** like a triangle. This needs one extra step: use **Mods** in GonDog with the `romfs` folder from your copy.
- **GonDog leaving the console on a black screen** if the internet connection did not respond.
- **Zelda failing to launch after copying files 3 and 4 to the SD card.** GonDog fixes this with **Repair**.
- **GonDog getting stuck at 100%** while optimizing the game.

Implemented, but not yet verified during gameplay: the Poe paintings in the Forest Temple that reduced FPS, and a crash when loading a save with memory full.

**Still pending:** thin black lines on some floors and stuttering when entering a new area.

### Performance improvements

Measured on our console, in handheld mode and unplugged. These come from different play sessions, so the gains do not add up.

- **About 300 MiB more memory for the game.** GonDog was not preparing a file that frees it up. Performance quality went from 19–21 to 26–29 FPS.
- **All fast shaders:** GonDog creates around 43,000; previously, it was around 12,400. Drawing each group of leaves costs 18% less.
- **Lighter distant bushes:** in a demanding Kokiri Forest view, frame time dropped from 48 to 44 ms with Distant plants set to Minimum.
- **Hidden objects are discarded earlier:** 1.75 ms less per frame on Extreme.
- **Graphics work uses another core:** 1 ms less per frame and one third fewer slow frames.
- **Shorter memory pauses:** 12% fewer slow frames.
- **Less SD card stuttering:** from about 6 to about 3 stutters per minute. Different areas were tested, so this is only a rough indication.
- **Memory compressor runs 2–4 times faster,** measured on PC.

### Additions

In the game:

- **Adventure (Aventura),** a quality preset that adjusts automatically in each area.
- **Minimum (Mínimo),** for those who only want speed.
- **Fine settings (Ajustes finos),** collapsed to stay out of the way. Each option explains what it does and how much the last change cost.
- **New options:** Fog, Leaves and grass, and Handheld objects.
- **Up to 16 mods at once,** previously 8.

In GonDog 1.4:

- **Fast shaders on the console itself,** without a PC.
- **[GonDog for PC](#gondog-for-pc-faster),** for Windows and Linux.
- **13 mods with pictures and a button,** plus your own, uploaded from your phone or PC.
- **Custom Zelda icon** in the HOME menu.
- **Spanish and English support.** The in-game menu is still only in Spanish.

And in 1.4.2:

- **Have Zelda in a single NSP?** You can now update to 202 from the console without copying the game again.
- **Shaders in less time:** it first creates only those used during gameplay and those that fix issues.
- **Bushes flickering up close:** fixed. Everyone was affected.
- **Finds your game in more locations:** in `base/`, in another folder, or split into chunks of a different size.
- **Clearer reports:** they say what is missing and which background programs you have running.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Graphics quality: press + and − together

<p align="center"><img src="docs/gondog/menu-mas-menos.webp" width="760" alt="Drawing of a Switch with the − and + buttons highlighted and the graphics menu open: a scroll with Image and Landscape sections"></p>

The in-game menu is in Spanish; its labels are included below to help you find each option.

1. **Load your save.** The menu is only available during gameplay.
2. **Press + and − at the same time.** − is on the left and + is on the right.
3. **Change quality with left and right on the D-pad.** Changes apply immediately, without restarting. Use up and down to move between rows.
4. **Close with B**, or press + and − again. Your settings are saved.

| Quality | Purpose | Resolution | Plants |
|---|---|---|---|
| **Minimum (Mínimo)** | Speed only | Lowest | None |
| **Performance (Rendimiento)** | Most stable | 546×307 or higher | Few |
| **Medium (Medio)** | A little prettier | Varies by area | Medium |
| **Adventure (Aventura)** (start here) | Adjusts automatically in each area | Varies by area | All |
| **Extreme (Extremo)** | Everything at maximum; most demanding | 1024×576 | All |
| **TV (Tele)** | For docked mode | 640×360 or higher | Medium |

- **Adventure (Aventura)** checks how demanding the area is and adjusts the image gradually: underwater and indoors it looks better, while in large fields it prioritizes FPS.
- **Fine settings (Ajustes finos):** expand them to change each setting individually. Each option explains what it does.
- **Docked and handheld modes each save their own quality setting.** The first time you dock the console, open the menu and select **TV (Tele)**.
- **The game does not pause** while the menu is open. Link stands still, but enemies do not.
- FPS is shown at the top of the menu.
- **Crashing or no longer launching after raising quality?** Delete `menu.txt` and `menu-dock.txt` from `switch/ounce2nx/games/oot-test/` and return to Adventure.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Fast shaders: one button

**These provide the biggest FPS boost, and are not included in the download:** the shaders come from your copy of the game. Since GonDog 1.4, the Switch itself creates them, without a PC.

1. Open GonDog with Zelda closed and the console plugged in.
2. Go to **Prepare** and press **Prepare all**. It takes around half an hour from scratch, or about 10 minutes if you are coming from another version.
3. Once it finishes, play. The remaining shaders are optional and take much longer: they are for places you rarely visit. Pause with **B** whenever you like and resume another day from where you left off.

Half an hour is an estimate. On our console, 2,782 shaders took eleven and a half minutes.

**Want it faster?** With [GonDog for PC](#gondog-for-pc-faster), your computer creates them in less than an hour and transfers them to the Switch over the cable.

These are the same ones we use, checked one by one. **If you created them with an earlier version or the PC program,** GonDog only creates those that changed.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## GonDog, the app

One button gets the game ready. Everything comes from your copy, on the console itself.

| Prepare | Mods | Cover |
|---|---|---|
| <img src="docs/gondog/app-preparar.png" alt="GonDog's Prepare screen, with everything ready"> | <img src="docs/gondog/app-mods.png" alt="GonDog's mod list"> | <img src="docs/gondog/app-portada.png" alt="Screen for choosing the game icon"> |

- **Prepare:** installs the recommended version, optimizes textures, adds sharp ground textures and high-resolution Link textures, and creates fast shaders. If anything is missing, it asks for it: drop the files from your PC onto the page opened by the Switch.
- **Mods:** 13 mods from [GameBanana](https://gamebanana.com) at the press of a button: alternate Links, swords, shields, and enemies. Downloads come from each author's page. You can also upload your own from a phone or PC, and enable or disable them there.
- **Complete trees:** when preparing the game on PC, nearby pine trees and hedges could turn into a triangle. GonDog searches your card and restores them automatically. If it cannot find them, it extracts them from the `romfs` folder of your copy.
- **Cover:** changes Zelda's icon in the HOME menu, using one of ours or your own image.
- **Versions:** installs whichever version you want, backing up the previous one.
- **Report:** collects logs for you to download to your phone using a QR code.
- **Notifications:** tells you when something new is available, including app updates.

### GonDog for PC, faster

The same app, for Windows and Linux. It does the work on your computer and transfers it to the Switch over USB. No installation is required.

1. Download `GonDog-Windows.exe` (Windows 10 or 11) or `GonDog-Linux-x86_64.AppImage` from the [latest release](../../releases/latest). On Linux, mark it as executable.
2. On the Switch, with Zelda closed, open **DBI** and choose **Run MTP responder**. Connect the cable. Do not launch DBI through Zelda's icon: installation would close it.
3. Open GonDog on your PC: it detects the console automatically. Go to **Prepare** and press **Prepare all**.

- **No cable:** insert the SD card into your PC and select it when opening the app.
- **Cable disconnected?** Completed work stays on the PC. Reconnect to resume where it left off. Do not open Zelda until it finishes.
- You need 20 GB of free space on the PC while optimizing the game; temporary files are deleted afterward. This is not needed when the SD card is inserted into the PC.
- Change the **cover** from the console.
- Windows may warn that it does not recognize the program: select **More info**, then **Run anyway**.
- **The Windows version is new** and we have not yet tested it on an actual Windows system. If it fails, [let us know](../../issues/new).

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Install

Step by step, with animations: **[sthifen.github.io/Oot-GonDog](https://sthifen.github.io/Oot-GonDog/)**

1. Get the game running with [Ounce2NX for Zelda](OUNCE2NX.md) and your own copy.
2. Download `gondog.nro` from the [latest release](../../releases/latest) and put it in `switch/gondog/` on the SD card.
3. Open it from the homebrew menu, with Zelda closed, an internet connection, and the console plugged in.
4. Go to **Prepare** and press **Prepare all**: it installs the version, optimizes the game, and creates the [fast shaders](#fast-shaders-one-button).
5. Once in the game, press **+ and − together** to [choose the quality](#graphics-quality-press--and--together). Start with **Adventure (Aventura)**.

Before compressing textures, back up `romfs.o2n-image`: the app cannot undo this operation.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## The techniques

<p align="center"><img src="docs/gondog/medidas.webp" alt="Measured reductions from six techniques"></p>

| | Technique | What it does | What we measured | By |
|---|---|---|---|---|
| 🧩 | **Translated shaders** | Converts Switch 2 shaders to Switch 1 code on PC | Without this, nothing is drawn | Ounce2NX |
| 🕸️ | **Emulated meshes** | Switch 1 has no mesh shaders: compute is used instead | Without this, much of the world is missing | arthur-moebios |
| 💡 | **One light instead of eight** | Each vertex reads only the light probe with the highest weight | 0.486 → 0.068 µs per vertex, 7 times less | sthifen |
| 🖼️ | **Trimmed textures** | Removes texture levels that are never drawn | 18,045 textures: 2231 → 213 MiB | sthifen |
| 🎥 | **Only what the camera sees** | Objects outside the view are not drawn, nor are their shadows | Not measured separately | sthifen |
| 🏔️ | **Distant and tiny objects skipped** | Distant objects that are barely visible are not drawn | Not measured separately | sthifen |
| 🌿 | **Still plants** | Grass and leaves without wind, with fewer plants at greater distances | Grass 6.3 → 3.9 ms; leaves 3.45 → 2.46 ms | sthifen |
| 📦 | **Compressed RAM** | Stores unused memory in compressed form | About 890 MiB compressed to roughly 40% of its size in one play session | Ounce2NX, arthur-moebios, WhiteCoreWebUI |
| 🎞️ | **Generated frames** | Creates an intermediate image between two real frames | Cost dropped from 8.6 to 4.4 ms. Disabled since version 100: leaving it off gives the game more GPU time | sthifen |
| ⏱️ | **Real-time speed** | Advances the game according to elapsed time, up to 30 FPS | Emulated on PC: 37 ms per frame gives 27 FPS at normal speed | sthifen |
| 🔁 | **Fewer repeated commands** | Avoids resending GPU state that is already set | 4000 → 1700 calls per frame | Ounce2NX |
| 🎚️ | **+ and − menu** | Changes resolution, distance, and plants while the game is running | 6 quality presets | sthifen |
| 🧺 | **Batched meshes** | Groups small meshes into a single submission | Not measured separately | WhiteCoreWebUI, sthifen |

Measurements come from different tests, so the gains do not add up. What was tested, what worked, and what did not are in the [full history (Spanish)](gondog/sthifen/historial/HISTORIA.md).

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Help improve it

- **Crashed or looks wrong?** Go to **Report** in GonDog before playing again and [open an issue](../../issues/new).
- **A developer?** Start with [gondog/LEEME.md (Spanish)](gondog/LEEME.md). The graphics engine is in `src/runtime/nvn_dk.c`.
- **Enjoyed it?** Leave a ⭐ so more people can find it.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Credits and licenses

[traumzip](https://github.com/traumzip/Ounce2NX) created Ounce2NX. [arthur-moebios](https://github.com/arthur-moebios/Ounce2NX) made the Zelda port we build on, and [WhiteCoreWebUI](https://github.com/WhiteCoreWebUI/Ounce2NX) continues it. [SkeletonsAreReal](https://github.com/SkeletonsAreReal) translated GonDog into English. Mods belong to their authors on GameBanana. The full list is in [OUNCE2NX.md](OUNCE2NX.md#credits).

The code is MIT-licensed, except for the GonDog app (`gondog/app`), which is GPL-3.0.

A fan project with no affiliation with Nintendo; game and console names belong to their respective owners. No games, keys, or shaders are included, and we do not help obtain them. Do not share files generated from your copy.
