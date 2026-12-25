# Gears of War 2 — native PC port (unofficial)

[![Latest release](https://img.shields.io/github/v/release/santiquiroz/gears-of-war-2-pc-port?label=release)](https://github.com/santiquiroz/gears-of-war-2-pc-port/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/santiquiroz/gears-of-war-2-pc-port/total)](https://github.com/santiquiroz/gears-of-war-2-pc-port/releases)
[![License: BSD-3-Clause](https://img.shields.io/github/license/santiquiroz/gears-of-war-2-pc-port)](LICENSE)
[![GitHub stars](https://img.shields.io/github/stars/santiquiroz/gears-of-war-2-pc-port?style=social)](https://github.com/santiquiroz/gears-of-war-2-pc-port/stargazers)

<a href="https://recomplauncher.com/game/gears-of-war-2-pc-port"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

**Website:** [santiquiroz.github.io/gears-of-war-2-pc-port](https://santiquiroz.github.io/gears-of-war-2-pc-port/)

Retail Xbox 360 Gears of War 2 statically recompiled from the player's own `default.xex` to native x64 code with the ReXGlue SDK. The game code is recompiled, not JIT-emulated; the GPU side is still a model of the Xbox 360 GPU in the SDK (command stream, runtime shader translation and guest-memory resolves — see [docs/PERFORMANCE.md](docs/PERFORMANCE.md) §1 and §4 for exactly what is native today and what is not). Players must own the game. An earlier fan port ("Hollow") was built from a leaked 2008 development build; this one runs the complete retail game.

The project's short name, `gow2-recomp`, names the release zip; the repository is `gears-of-war-2-pc-port`.

Leer en español: [README.es.md](README.es.md)

## Screenshots

![Title screen](docs/screenshots/title.jpg)
![Main menu](docs/screenshots/main-menu.jpg)
![PC Options menu](docs/screenshots/pc-options.jpg)
![Act 1, Jacinto Med](docs/screenshots/act1-jacintomed.jpg)
![Act 1 with 4K internal rendering (resolution_scale = 3)](docs/screenshots/act1-4k-internal.jpg)

*Act 1 with 4K internal rendering (resolution_scale = 3).*

![Original 720p rendering (left) vs 4K internal rendering (right)](docs/screenshots/scale-1x-vs-3x.jpg)

*Original 720p rendering (left) vs 4K internal rendering (right).*

## Status

- [x] Full campaign (acts 1-5) playable with keyboard and mouse or a controller
- [x] Native high resolution (`resolution_scale` 2 = 1440p, 3 = 4K internal)
- [x] Community game patches
- [x] FSR 1 upscaling and CAS sharpening (`present_effect`)
- [x] Texture packs: dump the game's textures, load your own higher-resolution versions
- [x] Mouse aim through the game's own PC mouse axes, with no stick dead zone (`gow2_mouse_aim`, on by default)
- [x] Gyro aiming with DualSense, DualShock 4, Switch Pro and other controllers with a gyroscope, and with the phone on Android: PC Options, Controls
- [x] FSR 4 and FSR 3.1 temporal upscaling (PC Options > Graphics > Upscaler; `gow2_temporal`, `gow2_upscaler`; off by default). The release has no DLSS; DLSS shows up in the menu with SDK DLLs you build yourself (0.2.8)
- [x] HDR10, FSR 3 frame generation, F12 screenshots and a mods folder (0.4.0, testing wanted)
- [x] Keyboard keys and mouse buttons handled as on a PC while a level is played (`gow2_native_keys`, SDK patch 0022); menus, the pause menu and cutscenes still pass through the emulated controller
- [x] Button prompts that follow the device you used last, live: keycap pictures of your keybinds for keyboard and mouse, the Xbox buttons, or PlayStation buttons (PS4: Share/Options, PS5: Create/Options) for a DualShock or DualSense (idea and SDK patch from @Flippage's Gears of War 3 recompilation, issue #25) (`gow2_keycaps`; build the pack from your own copy with `Build keycap pack.cmd` in the release zip, no Python needed since 0.2.9, or `scripts/build-keycaps.ps1` from source, see [tools/keycaps](tools/keycaps/README.md))
- [x] Ultrawide: a really wider picture (Hor+) instead of 16:9 with bars, up to 1680 pixels wide (`gow2_widescreen`, see [docs/WIDESCREEN.md](docs/WIDESCREEN.md)); works with the native renderer (on by default only on Android since 0.3.15; on PC a Graphics > Renderer > Native choice) and with the ROV render target path (Intel by default)
- [x] Field of view: the gameplay camera in percent of the original, 70-130 % (Display > Field of view, `gow2_fov`); aiming keeps its zoom and cinematics keep their framing
- [x] Native renderer (0.3.0): render targets are host surfaces instead of an emulated EDRAM buffer, and eligible resolves also write the textures that read them directly (after the console-style resolve into guest memory, which still runs). Draws come from the game's Direct3D calls only where the native front end is on (non-Mali Android by default; PC and Mali phones draw from the console command stream, and the command processor issues every draw either way) — see [docs/PERFORMANCE.md](docs/PERFORMANCE.md) §1. On by default only on Android since 0.3.15 (before: AMD, NVIDIA since 0.3.8, and Android); on PC it is a Graphics > Renderer > Native choice, since it smears on some cards (issue #26) (`gow2_native_renderer`)
- [x] Anti-aliasing: FXAA and FXAA Extreme (Graphics > Anti-aliasing, 0.3.4), on PC and Android
- [x] Graphics API on PC: Direct3D 12 (default) or Vulkan, experimental (PC Options > Graphics > Graphics API, `gpu_backend`, 0.3.8). On Vulkan the temporal upscalers are not available; FSR 1 and CAS are
- [x] Install from your own `.iso` on PC (0.3.6) and on Android (0.2.6)
- [x] Voices and subtitles in separate languages (0.3.7): English, Latin American Spanish or French voices; text in 9 languages ([docs/LANGUAGES.md](docs/LANGUAGES.md))
- [x] Full campaign play-through: two players finished acts 1-5 (issues #45 and #8)
- [x] System Link campaign co-op for up to four players (`gow2_coop_players`, off by default): four copies on one PC (loopback), and a PC with an Android phone on one LAN for two players, verified 2026-10-14 and 2026-10-15; Stage 2 (chapter changes, deaths, leave/rejoin, checkpoints, cinematics) verified with four copies on one PC on 2026-10-16; a phone and a PC on 0.2.0 joined one System Link lobby on 2026-10-16; 8 and 10 players are experimental (0.3.0, eight copies joined on one PC)
- [x] Internet play, experimental (`net_peers`, `net_public_address`, `net_allow_peers`): a phone on mobile data joined a PC-hosted campaign through ports opened by UPnP, verified 2026-10-15; a PC friend outside the network has not been tried yet
- [x] Co-op friendly fire and Go to player 1 (0.4.2, campaign co-op): players can hurt each other only while every player turns on PC Options > Multiplayer > Friendly fire (co-op), and only between human players; Go to player 1 (same menu) moves a stuck guest next to player 1 ([docs/PC_OPTIONS.md](docs/PC_OPTIONS.md#friendly-fire-and-go-to-player-1)). Every player needs 0.4.2. Since 0.4.5 the same menu holds a key (F6) and a controller combo for Go to player 1, and every campaign chapter is unlocked by default with Insane available from the start (Saves > All chapters and Insane unlocked)
- [x] In-game options menu (PC Options; Device Options on Android) ([docs/PC_OPTIONS.md](docs/PC_OPTIONS.md)): verified on a PC and on a Galaxy S25 Ultra on 2026-10-16
- [x] Game quality options: Graphics > Game quality with Low/Medium/High/Custom presets and 24 of the game's own engine settings (shadows, lights, bloom, motion blur, depth of field, ambient occlusion, flares, distortion, decals, fog, foliage, level of detail); all 76 keys in [docs/SYSTEM_SETTINGS.md](docs/SYSTEM_SETTINGS.md)
- [x] Update checker on PC and Android, and self-install on Windows and Linux (`gow2_update_check`, `gow2_update_auto_install`)
- [x] Automatic settings for integrated GPUs (720p internal, 2x anisotropic filtering, no per-frame guest memory re-upload) for handhelds and laptops
- [x] Android: the white objects/effects of the Vulkan renderer are fixed (0.2.3); object shadows are an option, off by default on Android
- [x] VSync waits for the display on D3D12 and the 30 fps cap holds with VSync off (0.2.4)
- [x] Split-screen campaign co-op on one PC (PC Options > Multiplayer > Split-screen players, then Co-op Campaign > Split-screen Campaign; two players, the game's own limit; the second player needs a controller, or the keyboard as player 1), verified 2026-10-22 with two players
- [x] System Link Versus: two copies on one PC joined a party and played Warzone on Avalanche on 2026-10-22
- [x] System Link Horde: two copies on one PC played wave 1 on Avalanche on 2026-10-22 (SDK patches 0049 and 0050)
- [ ] Android: a build from the repository reaches gameplay and joins a PC's System Link campaign, but is not finished yet; an experimental APK has been attached to every release since v0.1.2 (see [Android](#android-experimental)). The native renderer is on by default since 0.3.1. On a Galaxy S25 Ultra (720p internal, frame rate unlocked) the hospital runs at about 46-53 fps from a cool start and about 37 fps once the phone is warm (38 °C battery); the GPU is the limit, and it slows down as the phone heats up. Mali GPUs without the Vulkan feature `vertexPipelineStoresAndAtomics` (for example the Dimensity 8300's Mali-G720) start from 0.3.8 (issue #27). Since 0.4.3 the game survives leaving it and coming back (Home, another app, the screen turning off); up to 0.3.18 the return crashed ([docs/ANDROID.md](docs/ANDROID.md))

See [ROADMAP.md](ROADMAP.md) for the full plan.

## Download and play

Nothing of the game is included in the release. You need your own retail Xbox 360 copy of Gears of War 2 (title ID `4D53082D`): a disc image (`.iso`) of it, or a folder that has `default.xex` and the `GearGame` folder, which you can still make by extracting your ISO with [xdvdfs](https://github.com/antangelo/xdvdfs):

```text
xdvdfs unpack "Gears of War 2.iso" C:\Games\GoW2
```

The port was recompiled from the US retail disc (its default.xex); other releases such as the European disc are untested and can crash, and the log says at start which one you have (`XEX default.xex ...`).

Do not pirate the game.

### PC

Requirements: Windows 10/11 x64 and a DirectX 12 GPU, or a Vulkan GPU for the experimental Vulkan option (developed on an AMD Radeon RX 7800 XT).

1. Download `gow2-recomp-<version>-win64.zip` from the [latest release](https://github.com/santiquiroz/gears-of-war-2-pc-port/releases/latest) (the `.apk` is the Android build).
2. Unzip it anywhere and run `gow2.exe`. The exe is not signed, so Windows may show "Windows protected your PC": choose **More info**, then **Run anyway**.
3. The first launch asks for your `.iso`, or for `default.xex` in an extracted game folder (one that also has `GearGame`), and remembers the game folder in `gow2_game_path.txt` next to the exe. With an `.iso` it extracts it once into a `game` folder next to `gow2.exe`, which needs about 8 GB free on that drive; you can delete the `.iso` afterwards if you want. To pick another folder later, delete `gow2_game_path.txt`.

It does not ask when the game folder is inside the exe's folder or right next to it, when the exe's folder is inside the game folder, or when you pass the folder yourself (`--game_data_root` also takes the .iso):

```text
gow2.exe --game_data_root="C:\Games\GoW2"
```

`--game` is a short name for the same option.

The first time you play System Link co-op, Windows asks whether `gow2.exe` may use the network: allow it, or the other players will not find your game.

The first start, and the first start after an update that changes the graphics, compiles the shaders again: the window can sit on the title screen for a few minutes and Windows may call it "Not responding", and the first level takes a little longer to load. Leave it running; later starts use the saved shaders.

### Linux and SteamOS (experimental)

A native Linux build for Steam Deck, Legion Go with SteamOS and desktop distributions with Vulkan. It needs the extracted game folder (it cannot extract an `.iso` itself; use xdvdfs or copy the folder the Windows build made).

1. Download `gow2-recomp-<version>-linux-x86_64.tar.gz` from the [latest release](https://github.com/santiquiroz/gears-of-war-2-pc-port/releases/latest), extract it on the device itself (not on Windows) and copy everything inside its folder into the game folder, next to `default.xex`.
2. Run `./gow2.sh`. On SteamOS, add `gow2.sh` to Steam as a non-Steam game (in Browse, set File type to All Files) and leave Proton off. If Steam says "Unsupported file type", the files lost their executable permission, usually because they were extracted on Windows: open a terminal in the game folder and run `chmod +x gow2 gow2.sh`.

Since 0.4.2 it needs an x86-64-v3 CPU: Steam Deck, Legion Go, Intel from 2013 (Haswell) on and every AMD Ryzen; `gow2.sh` says so on an older CPU. The RenderDoc "Capturing Vulkan" overlay SteamOS showed with 0.4.1 is off since 0.4.2.

Since 0.4.5 the game picks the GPU on Linux like on Windows (first discrete, else integrated; `gow2_gpu` overrides it), and the Riftworm interior (act 5) no longer loses the GPU device on Vulkan. Under Proton, Vulkan is the recommended backend for that chapter.

It runs on Vulkan, so the Direct3D 12 features (FSR and DLSS upscaling, frame generation, HDR10, texture packs) are not available. Details, save locations and building it yourself: [docs/LINUX.md](docs/LINUX.md).

### Android (experimental)

Requirements: an arm64 phone with Android 10 or newer and Vulkan, and free space for a full copy of the game files.

1. Download `gow2-recomp-<version>-android-arm64.apk` from the [latest release](https://github.com/santiquiroz/gears-of-war-2-pc-port/releases/latest) and install it (Android asks you to allow installing apps from your browser or file manager).
2. Copy your extracted game folder, or the `.iso` of your disc, to the phone.
3. Open the app and tap **Choose game folder** (and pick that folder) or **Choose .iso file** (the app extracts the image itself; plain, XGD2 and XGD3 images work). The app copies the files into its own storage, which needs as much free space as the game takes, because the game cannot read files through the folder picker. With the folder from step 2 that is two copies; delete yours once the app has finished.

Instead of steps 2-3 you can copy the folder over USB from a PC, so that `default.xex` ends up in `Android/data/com.santiquiroz.gow2recomp/files/game/`, then tap **Check again**.

The settings menu is called Device Options on Android (the gear in the top-right corner). If the game closes unexpectedly, the next launch opens **Launch options** first: a few settings, a **GPU driver** choice (on Adreno, a Turnip .zip made for AdrenoTools in place of the phone's driver), **Safe mode** (no sparse GPU memory, 1x resolution, bilinear filter, the phone's driver), **Reset settings** and **Share last log**. To open it on purpose, long-press the app icon and choose **Launch options**. Status and known limits: [docs/ANDROID.md](docs/ANDROID.md). In Device Options, drag a finger over the list to scroll it (0.3.8). On the Galaxy S25 Ultra (Adreno 830), StevenMXZ's Turnip v27.0.0-R3 ([freedreno_turnip-CI v40](https://github.com/StevenMXZ/freedreno_turnip-CI/releases/tag/v40)) used 13-15 % less GPU time per frame than the phone's driver in our December 2026 test, with no crashes; Banners' A8xx build of 2026-12-07 hung the GPU there. From 0.4.14 the APK includes that build: **Use the included Turnip** in Launch options installs it. Other phones are untested: if a driver misbehaves, Safe mode goes back to the phone's driver.

## Controls

| Action | Key |
|---|---|
| Move | W / A / S / D |
| Look | Mouse (or arrow keys) |
| Fire | Left mouse |
| Aim | Right mouse |
| Cover / roadie run / roll | Space |
| Melee / chainsaw (hold) | F or V |
| Use / pick up / revive | E |
| Point of interest | Q |
| Reload | R |
| Tactical display | G |
| Zoom | Middle mouse or Z |
| Weapons | 1–4 |
| Pause | Enter or Esc |
| Back | Tab |
| PC Options menu | F10 |

A controller works at the same time. Its buttons can be remapped in PC Options > Controls > Controller buttons (every controller SDL knows, Xbox included; saved as `pad_map_*`). All bindings are in `gow2.toml`.

## Settings

Everything here can be changed in game from Options > PC Options (or F10, or Back+Start); see [docs/PC_OPTIONS.md](docs/PC_OPTIONS.md). On Windows PC Options also opens before the game loads, with a Play button (turn it off in System > Show options at start). Player settings live in `%LOCALAPPDATA%\GearsOfWar2PC\gow2.toml` on Windows and `~/.config/gow2/gow2.toml` on Linux. `gow2.default.toml` beside the executable is loaded first on every start, then player settings override it; an old `gow2.toml` beside the executable is moved to the user folder on first start. Add `portable.txt` beside the executable to keep settings and the remembered game path there. Command-line flags (`--name=value`) override the file. Main keys:

The Graphics tab includes **Game quality**: Low / Medium / High (retail) presets and 24 individual engine quality controls, all applied after a restart. High restores retail quality; Auto keeps platform defaults (retail on PC, which is already the highest choice in every row; Android turns object shadows off). See [the key inventory and presets](docs/SYSTEM_SETTINGS.md).

Voices (English, Latin American Spanish or French; `gow2_voice_language`) and subtitles and text (9 languages; `user_language`) are chosen separately in PC Options > System and apply after a restart.

- `fullscreen` — run fullscreen or windowed.
- `resolution_scale` — internal render resolution as a multiple of 720p: 1 = 720p, 2 = 1440p, 3 = 4K.
- `present_effect` — final image scaling: `bilinear`, `fsr` (AMD FSR 1 with sharpening, from a lower `resolution_scale`) or `cas` (sharpening only).
- `vsync` — vertical sync.
- `gow2_native_renderer` — `auto` (native only on Android since 0.3.15; emulated on PC), `on` or `off`.
- `gpu_backend` — `any` (Direct3D 12), `d3d12` or `vulkan` (experimental); needs a restart.
- `gow2_native_frontend` — draw source: `auto` (console commands on PC and Mali phones, Direct3D calls on other phones), `on` or `off`.
- `gow2_skip_intro_movies` — skips the Epic Games and Microsoft Game Studios logo videos at start.
- `gow2_post_load_pause` — seconds the loading screen stays after a campaign level has loaded (0-4; the original game waits 4, the port 1 by default).
- `gow2_skip_hint` — while a cinematic plays, a corner note shows the button that skips it (Back on a controller, Tab on the keyboard; only the host can skip). On by default.
- `gow2_launcher` — Windows: opens PC Options before the game loads, with a Play button (`false` goes straight into the game).
- `gow2_texture_pack` — Windows: the texture pack folder under `texture_packs` next to the exe, `textures` for the old `textures` folder, `off`, or empty to follow `texture_replace`; needs a restart.
- `gow2_texture_build_scale`, `gow2_texture_build_quality` — Windows: Build texture pack's scale (`2` or `4`) and format (`disc` keeps each texture's own, `bc7`).
- `present_letterbox` — Android: `false` fills a wider screen (cropped up to 10 % at the top and bottom, stretched sideways for the rest).
- `gow2_unlock_fps` — lifts the game's 30 fps cap (on by default on Android).
- `gow2_fps_cap` — frame rate limit while unlocked (0 = no limit; 45 by default on Android, snapped to the nearest rate that divides the screen refresh).
- `gow2_fps_cap_adaptive` — steps the limit down when the game cannot hold it and tries the higher one again later (on by default on Android).
- `gow2_render_scale` — 3D render scale in percent (100, 85, 75 or 50; 75 by default on Android, 100 elsewhere; needs a restart).
- `gow2_show_fps` — shows the game's frames per second and frame time in a corner.
- `gow2_audio_volume` — master volume in percent.
- `gow2_black_shading_fix` — correct character lighting.
- `gow2_texture_streaming_fix` — bigger texture pool, less pop-in.
- `gow2_aniso16` — 16x anisotropic filtering.
- `gow2_ao_upscaling_fix` — ambient occlusion without artifacts when scaled.
- `gow2_dof_upscaling_fix` — depth of field without artifacts when scaled.
- `gow2_temporal`, `gow2_upscaler` — temporal upscaling: `gow2_temporal = true` with `gow2_upscaler = "fsr4"` (Radeon RX 6000/7000/9000 where AMD's driver offers it) or `"fsr3"`; off by default (Direct3D 12 only).
- `gow2_nr` (experimental, off by default, Direct3D 12 with the temporal upscaler on) — runs a neural denoise filter on the render-size frame before FSR/DLSS. It needs `acu_nr_bridge.dll` (built from [acu-modding](https://github.com/santiquiroz/acu-modding)) and its `dlssnr-amd\` network folder in `gow2_nr_dir` (empty = `%LOCALAPPDATA%\GearsOfWar2PC\nr`); the port does not include them, and without them the filter stays off. Tuning: `gow2_nr_reuse` (run the network every Nth frame, default 3), `gow2_nr_intensity`, `gow2_nr_reject` (history rejection), `gow2_nr_temporal` (temporal stability of the filter's edit, default 0.67), `gow2_nr_small` (smaller distilled network), `gow2_nr_priority` (GPU queue priority of the network: `high` by default, or `medium`, `low`, `realtime`, `default` for the driver's). Measured on a Radeon RX 7800 XT at 2560x1408 with FSR 4 (chapter 5): with the frame rate capped at 60, no frames lost and the network result is under 2 frames old; uncapped, 98 -> 84 fps. At the driver's default priority a capped frame rate leaves the network 40-50 times slower and its result up to a second old; `high` keeps it fast there but costs those uncapped frames. The bridge must come from acu-modding with the `queuePriority` field (the log says `cola high`); an older one fails with `NR: create failed`. `gow2_nr_gpu` picks the GPU that runs the network: `game` (default), `other` (the discrete AMD GPU with the most video memory that is not the game's; integrated GPUs are skipped) or part of an adapter's name; the game keeps rendering on its own GPU and the network's input and result cross the PCIe bus on every job, so the bridge must be built for the second card's architecture (RDNA 3 or RDNA 4). Once the bridge is installed, the neural filter rows appear in PC Options > Graphics.
- `mnk_sensitivity` — mouse sensitivity.
- `gow2_save_dir` — folder for saves, profile settings and achievements; point it at a OneDrive, Google Drive or Dropbox folder to keep the campaign in the cloud ([docs/SAVES.md](docs/SAVES.md)).

The community patches come from [xenia-canary/game-patches](https://github.com/xenia-canary/game-patches) (authors illusion and boma); the patched sites and values for this XEX are applied to the generated code, each behind its `gow2_*` setting.

On Windows and Linux, the game checks GitHub for a new release at most twice a day and sends nothing else. Turn this off in PC Options > System, or set `gow2_update_check = false` in `gow2.toml`. Android keeps its own checker.

When `gow2_update_check` is on and a newer release exists, the game downloads its platform's archive in the background when `gow2_update_auto_install` is on (the default). It checks the archive against the release's `.sha256` file and unpacks it into `.gow2-update/` inside the game folder. It installs on the next start, replacing the game files in place and keeping the old ones as `*.gow2old` until the new version has started; it then deletes them. Settings, saves, mods, texture packs and installed game data stay. The game uses the `curl` and `tar` included with Windows 10/11 and Linux. PC Options > System > "Update and restart" downloads the update if needed, installs it and restarts now.

To update manually, copy everything inside the archive's top-level folder over the game folder (the `.zip` on Windows or `.tar.gz` on Linux). The archive ships defaults as `gow2.default.toml`; they load on every start, so changed defaults arrive without replacing your choices.

## Performance

Chapter 2 hospital, frame rate unlocked: about 260 fps at 1440p internal on a Ryzen 9 7900X3D + Radeon RX 7800 XT with the native renderer (0.3.8; 0.3.3-0.3.7 ran at about 150 because the native front end was on by default); 60 fps (the limit) with the GPU at about 55 % on a GTX 1070; about 46-53 fps from a cool start on a Galaxy S25 Ultra at 720p. Where the frame time goes on PC and Android, why the port needs more GPU than "Hollow", and the ranked plan to cut it: [docs/PERFORMANCE.md](docs/PERFORMANCE.md). For bug reports, `gow2_frame_log = true` logs FRAMESTATS frame times every 5 s and `d3d12_stats_log = true` logs D3D12 counters. Since 0.4.3 the recompiled code keeps the Xbox 360 CPU's registers in host registers instead of memory: `gow2.exe` shrank from 90 to 72 MB and on Linux the main game thread runs about a third fewer instructions a frame; the PC frame rate above did not change, because the GPU side sets it. Since 0.4.4 each Vulkan render pass (Android, Linux, Vulkan on Windows) covers only the area its draws and clears write instead of the whole render target, which phone GPUs load and store at every pass; it is not measured on a phone yet.

## Modern enhancements

- Native resolution via `resolution_scale` (see Settings).
- FSR: the release runtime is built with AMD FidelityFX. `present_effect = "fsr"` renders at a lower `resolution_scale` and upscales with FSR 1 plus sharpening; `"cas"` only sharpens. Measured with `resolution_scale = 1` and FSR 1 to 1440p: about 85 fps in Act 1. Since 0.4.2 the FSR softening, CAS sharpness and dithering change at once from PC Options, without a restart.
- Temporal upscaling: FSR 4.1 on Radeon RX 6000/7000/9000 (RX 6000 since FSR SDK 2.4, where AMD's driver offers it) and FSR 3.1 on other GPUs, through AMD's signed FSR SDK 2.4 DLLs, ported from the Gears of War: Judgment recompilation. Off by default: choose it in PC Options > Graphics > Upscaler (or set `gow2_temporal = true` and `gow2_upscaler = "fsr4"` or `"fsr3"`), and lower `resolution_scale` so the upscaler has room to work. FSR 4 was checked in game on a Radeon RX 7800 XT (1280x704 upscaled to 2560x1408).
- HDR10 (0.4.0, Direct3D 12): PC Options > Display > HDR, then restart, with HDR on in Windows. Paper white and peak brightness are adjustable; the log says `HDR10: on (...)` or why it stayed off. Testing wanted: [#47](https://github.com/santiquiroz/gears-of-war-2-pc-port/issues/47).
- FSR frame generation (0.4.0, Direct3D 12): PC Options > Graphics > Frame generation = FSR (4 or 3), with the FSR 3.1 or FSR 4 upscaler, then restart. It uses FSR 4 frame generation where the driver offers it (today Radeon RX 9000) and FSR 3 elsewhere. It doubles the displayed frame rate, and since 0.4.23 it estimates how the characters move from the picture, so Marcus no longer turns double when you turn the camera (`gow2_fg_object_motion = false` goes back). With the VRR frame cap (`gow2_fps_cap = -1`) the cap is halved so the doubled rate stays under the refresh rate. Testing wanted: [#48](https://github.com/santiquiroz/gears-of-war-2-pc-port/issues/48). Frame generation runs on the GPU that renders the game; to put it on a second card, plug the monitor into that card and use an external dual-GPU frame generator such as Lossless Scaling with the port's own frame generation off.
- F12 screenshots (0.4.0): the game picture without menus as a PNG in `Pictures\Gears of War 2 PC` (PC Options > System).
- Mods (0.4.0): a `mods` folder next to `gow2.exe` for stacked texture packs and loose game files in the COGBox layout, plus PC Options > Graphics > Keep original menus and text. See [docs/MODDING.md](docs/MODDING.md). Testing wanted: [#49](https://github.com/santiquiroz/gears-of-war-2-pc-port/issues/49).
- DLSS: the release does not ship it (NVIDIA's DLSS SDK license does not allow it in an open-source release; see THIRD_PARTY_NOTICES.md), the same way the project ships no game art. Two ways to add it yourself: [OptiScaler](https://github.com/optiscaler/OptiScaler) with FSR 3.1 or FSR 4 selected in the port (reported by players; in OptiScaler, DLSS presets K or J look sharper than L and M), or build the SDK DLLs from source with your own copy of NVIDIA's DLSS SDK: `scripts/build-sdk.ps1` (without `-NoDlss`), then copy `rexruntime.dll`, `rexgpu-xenos.dll` and `nvngx_dlss.dll` next to the release `gow2.exe`; PC Options then offers DLSS. Confirmed on an RTX 5060 Ti (issue #18).
- Texture packs: see the next section. Tested with a texture replaced by a version twice its size:

  ![A title-screen texture replaced by a recoloured 2048x2048 version](docs/screenshots/texture-pack-test.jpg)

## Texture packs

The easy way on Windows: dump with PC Options → Graphics → Texture pack set to Off, then **Build texture pack** upscales your dump with Real-ESRGAN on your GPU and writes a pack you pick in Texture pack. See [docs/TEXTURE_PACKS.md](docs/TEXTURE_PACKS.md) for the steps and the video memory it costs, and [docs/MODDING.md](docs/MODDING.md) for the `mods` folder (stacked packs, loose-file mods, keeping the original menus and text). The steps below make a pack by hand.

Replace game textures with higher-resolution versions (for example upscaled 4x). Packs come from each player's own copy; making and sharing them is up to their authors. This project does not publish or link packs made from the game's textures.

1. Set `texture_dump = true` in `gow2.toml` and play. Dumps land in `textures\4D53082D\dump` next to `gow2.exe`, one `.dds` file per unique texture, named `<hash>_<format>_<width>x<height>.dds`. Videos and other textures that change every frame are skipped.
2. Convert the dumps to PNG with `tools\texpack.py` (included in the release; needs Python 3 and Pillow, `pip install pillow`): `python tools\texpack.py to-png textures\4D53082D\dump work` converts the whole folder.
3. Upscale the PNG with any tool (Upflow on AMD GPUs, chaiNNer, Upscayl).
4. Convert back with a full mip chain: `python tools\texpack.py from-png work textures\4D53082D\replace`. File names are kept; the game matches each file by the hash at the start of its name. This writes uncompressed DDS; for files about 4x smaller compress with Microsoft texconv instead: `texconv -f BC7_UNORM -m 0 file.dds`.
5. Set `texture_replace = true` in `gow2.toml` and play. Before upscaling everything, check that replacement works with a solid color: `python tools/texpack.py tint <dump.dds> <replace.dds>` and look for the tinted texture in game.

A replacement is picked up when it has at least as many mip levels as the game texture (a full chain down to 1x1, which `from-png` writes), keeps the same aspect ratio, and is at least as large as the original.

## System Link

Campaign co-op over System Link works between PCs and between several copies on one PC; an Android build joined a PC for two-player co-op. It is off by default: set `net_link_active = true` in `gow2.toml` (or pass `--net_link_active=true`) on every player's copy, and use the same build everywhere; `gow2_coop_players` 3 or more turns it on by itself. The game's UDP port 1000 becomes 41000 on every platform (`net_port_offset`, because Android cannot bind ports below 1024) and the System Link beacon uses UDP 14001, so a PC that hosts needs a Windows Firewall rule for those two ports. `system_link_trace = true` logs every network and session call the game makes (`[netlink]` lines).

- [docs/NETWORK_PLAY.md](docs/NETWORK_PLAY.md): a PC and a phone on one network, the settings, several copies on one PC, troubleshooting.
- [docs/COOP_N_PLAYERS.md](docs/COOP_N_PLAYERS.md): Stage 2 co-op with more than two players covers chapter changes, deaths, leave/rejoin, checkpoints and cinematics; what is still missing includes co-op splits, vehicle exit, the Ride-Reaver section and four PCs over the internet.
- [docs/ONLINE.md](docs/ONLINE.md): playing over the internet. From the repository (not in the release zip), [`scripts/host-online.ps1`](https://github.com/santiquiroz/gears-of-war-2-pc-port/blob/master/scripts/host-online.ps1) `-Start` opens UDP 14001 and 41000 through UPnP on every router between the PC and the internet, with a lease (6 h by default, 24 h at most), and schedules an automatic `-Stop` for the end of the lease; `-Stop` closes them. Run `-Stop` after every session: some routers ignore the lease. Without UPnP: forward by hand; with no open ports: Tailscale or ZeroTier. Verified on 2026-10-15: a phone on mobile data joined a PC host behind two routers in a row.

Versus works over System Link: in Multiplayer set Match Type to System Link, create the party on one copy and join it from the System Link Browser on the others (two copies on one PC played Warzone on 2026-10-22). Horde works the same way from the Horde menu (two copies played wave 1 on 2026-10-22). See [ROADMAP.md](ROADMAP.md).

## Known issues

- **Where to put DLC ([#56](https://github.com/santiquiroz/gears-of-war-2-pc-port/issues/56)).** Put each extracted package folder under `0000000000000000/4D53082D/00000002/` inside the port's [user data folder](docs/SAVES.md#where-the-port-writes). On Windows that defaults to `%LOCALAPPDATA%\GearsOfWar2PC\user`; on Android, `Android/data/com.santiquiroz.gow2recomp/files/gow2`. The port looks for folders rather than raw packages. DLC compatibility is unverified, and support for Title Update 6 (*Road to Ruin*) is still tracked in [#13](https://github.com/santiquiroz/gears-of-war-2-pc-port/issues/13).
- **"Bad Image ... rexruntime.dll ... 0xc0e90002" on Windows 11.** That is Smart App Control blocking the release's DLLs because they are not code-signed yet; the files are not damaged. Turning Smart App Control off (Windows Security → App & browser control) lets the game start, but Windows cannot turn it back on without a reinstall, so decide with that in mind. Signing the releases is being looked into.

- **Mouse aim changed in 0.1.1.** In 0.1.0 the mouse was turned into a right-stick movement, and the game ignored any stick deflection under 30% (its `DeadZone=0.3` binding). Now the mouse goes through the game's own PC mouse axes (`gow2_mouse_aim`), with no dead zone, while controllers keep the game's own aiming. Keys still pass through an emulated controller. Reports of how it feels are welcome in an issue.
- **Hints show Xbox button pictures.** Menu prompts follow the device you used last, switching live: keyboard keys ([Space], [E]...) after keyboard or mouse input, the Xbox buttons after an Xbox controller, PlayStation buttons (PS4: Share/Options, PS5: Create/Options) after a DualShock or DualSense (`gow2_prompts` = `auto`; `keyboard`, `controller` and `playstation` fix one choice at launch; on Android the choice is still made at launch and there is no `playstation`). PlayStation controllers are now detected through SDL (before, only XInput pads counted); their buttons come from the keycap pack, so rebuild it with `Build keycap pack.cmd` (without a 0.3.5 pack they show Xbox buttons). Idea and SDK patch from @Flippage's Gears of War 3 recompilation (issue #25). A menu already on screen changes the next time it opens; the tutorial hint pictures have their Xbox button circles removed while keyboard prompts show (the hint text names your key), and any other art with buttons painted in still shows Xbox buttons. Gameplay prompts (pick up, reload, take cover) draw the button straight from the game's button font (issue #21): with the keycap pack they show your keys (confirmed in game in #21 with v0.3.4), and with text labels they keep the Xbox buttons ([docs/PROMPTS_GAMEPLAY_FINDINGS.md](docs/PROMPTS_GAMEPLAY_FINDINGS.md)).
- **Green-looking lighting** has been reported on skin, lights and the menu flames; it has not been reproduced on the development PC yet. Screenshots are welcome in an issue.
- **Co-op with three or four players is new.** Stage 2 has been tested with four copies on one PC: players 3 and 4 keep their bodies and weapons through chapter changes and travel, respawn, leave and rejoin, return after checkpoint loads, hide during cinematics, stay unharmed on foot while a hero rides, and are moved next to Marcus or Dom by the host when left far behind. Co-op splits, getting out of a vehicle, the Ride-Reaver section, joining during a cinematic, long real combat, four PCs over a LAN or the internet, and Android with 3+ players have not been tried ([docs/COOP_N_PLAYERS.md](docs/COOP_N_PLAYERS.md)).
- **Every player needs the same release.** Everyone must run the same version; co-op settings and the player count do not need to match: the host's apply. Since 0.4.8 campaigns whose peers run a different release stay hidden, two-player games included.
- The full campaign (acts 1-5) has been finished by two players (issue #45, issue #8). On 2026-10-22 `scripts/chapter-sweep.ps1` travelled to each of the 29 chapters and played a minute of scripted movement and fire in each with no missing-function crash; one run hit a GPU timeout (TDR) in chapter 23 that three later runs did not repeat.
- **Native renderer smears on some GPUs** (RX 7900 XT, RX 9070 XT, RTX 3070 Ti; issue #26); since 0.3.15 Automatic uses Emulated (EDRAM) on PC.

## Building from source

See [BUILDING.md](BUILDING.md). The main scripts are `scripts/build.ps1`, `scripts/build-sdk.ps1` (optional — adds FidelityFX/FSR, temporal upscalers and system link tracing) and `scripts/package.ps1`.

## Finding the functions codegen misses

`tools/harvest_hints.py` scans the decrypted image (exported from Ghidra with `tools/ghidra/ExportImage.java`) against a baseline codegen without hints (`scripts/codegen-baseline.sh`) and emits `hints/harvested.toml`: adjustor thunks, `.pdata` entries, code pointers stored in `.rdata`/`.data` and addresses built in code with `lis`+`addi`/`ori`. Hints that split an existing function are detected from the codegen log by `tools/hint_fixpoint.py` and kept out through `hints/denylist.txt`. Anything still missing is found at runtime by `scripts/run-harvest-loop.sh` (boot, read the "unregistered function" FATAL, add it to `hints/runtime.toml`, rebuild). `scripts/chapter-sweep.ps1` does the same for all 29 chapters in one pass by travelling to each (see [docs/TEST_TOOLING.md](docs/TEST_TOOLING.md)).

## Contributing

Contributions are welcome through pull requests on GitHub, one pull request per feature or fix. See [CONTRIBUTING.md](CONTRIBUTING.md) for the rules. Bug reports go through issues with the newest `gow2_*.log` attached (on Android: Launch options > Share last log). For a Windows crash, also attach `gow2_crash.log` from beside `gow2.exe` before restarting; if you already restarted once, attach `gow2_crash.prev.log` instead.

## Credits

- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) (BSD-3-Clause, derived from Xenia) — runtime and code generator.
- [OverkillLabs3/gears-judgement-recomp](https://github.com/OverkillLabs3/gears-judgement-recomp) (Gears of War: Judgment on ReXGlue, BSD-3-Clause) — this repo copies `tools/patch_switch_traps.py` and `tools/check_objects_fresh.py` from it and adapts `scripts/build.ps1` from its `scripts/build.ps1`. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- [XenonRecomp](https://github.com/hedge-dev/xenonrecomp) (hedge-dev).
- [Xenia](https://github.com/xenia-project/xenia).
- AMD FidelityFX SDK: FSR 1 and CAS (MIT). The FSR 4 and FSR 3.1 DLLs in the release are AMD's signed binaries, redistributed under AMD's license, not MIT (see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
- NVIDIA DLSS SDK (builds from source only; not in the release).
- [PresentMon](https://github.com/GameTechDev/PresentMon) (used for measurements).

## Legal

Unofficial project. Not affiliated with or endorsed by Microsoft, Xbox Game Studios, The Coalition, or Epic Games. All trademarks belong to their owners. This repository's own code is licensed under the BSD-3-Clause License — see [LICENSE](LICENSE).

The screenshots (`docs/screenshots`, the `docs/assets/img` files other than `icon-320.webp`, `docs/assets/og-image*.jpg` and `assets/icon/og-image*.png`) show Gears of War 2 content, © Microsoft Corporation (originally © 2008 Epic Games, Inc.), captured from the game running in this port. They are not covered by the BSD-3-Clause license. The release zip also carries AMD and Microsoft runtime DLLs under their own licenses ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
