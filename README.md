# Kuri - LPZ

A single PS5 payload for **Grand Theft Auto VI** (`PPSA38500`, `v01.002.001`) that combines frame generation, an FPS unlock and an image filter, and is built to live next to **VI-Patch** without touching it.

It is a derivative work of [LPZ Framegen](https://github.com/Lilpez/LPZ-Framegen) by Lilpez (v1.3.1), with the FPS-unlock work of [gk-lpz](https://github.com/gangouskhan/gk-lpz) and [HSgod's FPS Unlocker](https://github.com/HSgod/ps5-fpsunlocker-gta6) ported in, plus my own changes (listed below). **Almost all of the hard work here is theirs. See [Credits](#credits).** LPZ's original README is kept in `docs/README-LPZ-upstream.md`.

> **Status: experimental.** Everything below builds and passes the static checks in `tools/`, but there is no automated test on real hardware. Things marked *(untested)* have only been checked by reading and building. Use at your own risk.

## Version 1.1

New since v1.0:

- **VI-Patch tab** (only when VI-Patch is installed): every option of `vipatch.txt` on/off from the web page or the in-game menu.
- **Guard can be turned off** from the menu (MihawkGen and Lossless), instantly, without losing the image filter or the counter.
- **Guard speckle cleanup**: Guard is LPZ's original again; a separate pass right after it removes the fixed 1-2 px dots it could leave on fine textures, without touching the character, edges or text.
- **Sharpening and Color are independent switches**, and sharpening no longer boosts isolated bright/dark dots or leaves halos next to them.
- **Notifications like VI-Patch**: simple PS5 debug notifications plus a klog copy, instead of the system notification centre.
- The menu shows when a filter change still has to be applied ("Close the menu to apply the change"); "Filter applied" when it is done.
- `docs/porting`: the per-file patches are regenerated against the working tree, so they never lag behind.

## What it does

- **Frame generation** (from LPZ Framegen): MihawkGen on the console's GPU, with Guard (motion-vector / depth fixes), or the optional Lossless generator if you provide your own Lossless Scaling files through the LPZ builder.
- **FPS unlock** (from gk-lpz / HSgod): removes the 30 FPS cap so the game can run above 30 real frames.
  - **Use it with 120 Hz output**: every real frame gets a generated one (35 real -> 70 shown).
  - **At 60 Hz, unlock + frame generation does not work well** (the game stays at 30 real FPS). On a 60 Hz TV use the 60 Hz presets: game at 30 + frame generation = 60.
  - The **120 Hz mode is a separate option** from the unlock.
- **Presets**: 60 Hz, 60 Hz + Filter, 120 Hz, 120 Hz + Filter and Custom. "+ Filter" turns on the image filter with sharpen 8 and a color look.
- **Graphics**: Low shadows, Low reflections and Low volumetrics as separate switches (patch sites from HSgod's FPS Unlocker).
- **Image filter** (new, independent of the generator): works on top of MihawkGen and Lossless. In HDR only the sharpening applies (the color grade is made for SDR). *(HDR untested)*
  - Sharpen, two modes: **Standard** (local-contrast unsharp) and **FSR** (the RCAS pass of AMD FidelityFX FSR 1, with the RCAS denoise).
  - Color: brightness, contrast, saturation, vibrance, temperature, gamma, blacks, whites, and red/green/blue gain. **Sharpening** and **Color** are independent switches (either one can be on without the other); the color switch keeps your values when off. Sharpening does not boost isolated bright/dark dots (sparkles on wet surfaces such as blood) and limits halos next to them, while edges and texture keep their sharpness.
  - Reset to default.
- **Internal resolution**: Off (the game's own), 60 %, 55 % or 50 %. 65 % and 67 % crash the game and were removed.
- **Discreet FPS counter**: a small box in the top-right corner with the displayed FPS, the real game FPS and the **CPU and SoC temperatures** (the PS5 exposes a SoC sensor, not a separate GPU one). *(untested)*
- **VI-Patch tab** (only when VI-Patch is installed, i.e. `/data/vi-patch/vipatch.txt` exists): switch every option of VI-Patch's `vipatch.txt` on or off from the web page or the in-game menu. The list is read from the file, so new VI-Patch options show up by themselves. VI-Patch reads its file when the game starts, so changes apply at the next game launch. *(untested)*
- **Guard speckle cleanup**: Guard itself is LPZ's original (it fixes the character, subtitles and edges). Right after it, a small extra pass cleans the generated frame only: a pixel that sticks out from all its neighbours (an isolated 1-2 px dot) is pulled back into the range of its neighbours; lines, edges and textures are left alone. It only runs while Guard is on, in SDR. `guard_clean=0` in `/data/lpz/config.txt` turns it off. `mihawk.txt` shows `limpieza de puntos del Guard 1`. *(untested)*
- **Optional Guard** (Main tab, MihawkGen and Lossless): turn Guard off to leave the plain generator output (`guard=0` in `config.txt`). It takes effect at once, no remount, and the image filter and the FPS counter keep working. Without Guard there is no character / subtitle / edge fix and no motion blur. Resolution "Off" already runs without Guard. *(untested)*
- **HDR fixes from LPZ v1.3.3**: the third buffer uses the right memory type in HDR (the console freeze some testers saw when closing the game), the game's second video output no longer registers our buffer, and frame generation pauses safely if the game changes its display mode. No more "HDR is experimental" notice. *(untested)*
- **VI-Patch 1080p**: LPZ applies its own render resolution even if VI-Patch has `1080p=1` (the game stayed at 1440p and frame generation refused to start).
- **Notifications like VI-Patch**: simple PS5 debug notifications (`sceKernelSendNotificationRequest`), faster than the system notification centre, plus a copy in the klog (`[Kuri-LPZ]`).
- **Master switch** (web page, main screen): turns the whole payload off at runtime without restarting the console.
- **Hot reload**: loading a newer build from the console replaces the running one without restarting the PS5. If the game is open, the new build takes over from the next game launch. *(untested)*
- **Failures never rewrite your settings**: if Lossless or the image filter crashes or fails to mount, it is *suspended* (notification + red banner on the web page) but `config.txt` keeps what you chose. The **Reload** button on the web main screen (and in the in-game menu) retries everything without restarting the console. *(untested)*
- **Web settings** at `http://<PS5 IP>:7979` (small orange page with tabs, a progress bar while it works and a connection indicator) and the in-game menu (same tabbed layout) (default `L1 + R1 + Right`).

## Coexistence with VI-Patch

VI-Patch is a separate payload and is **not bundled and not modified**. The goal is that you keep all of its patches enabled.

- One owner per domain (FPS cap, resolution, close fix, 120 Hz). Weather fix and vignette removal are **not** part of this mod any more: use VI-Patch for them. Where both payloads touch the same site, VI-Patch wins at runtime and this payload yields.
- The payload's code lives in the tail of the game's own `.eh_frame` (made executable at runtime), its state is at RVA `0xDC86000` and the third-buffer routine was relocated, so none of it uses memory that VI-Patch reserves. `tools/check_regions.py` compares the used regions against VI-Patch's maps and fails the build on any overlap.
- Resolution is restored if another patch changes it; with resolution "Off" this payload does not touch it.

Details: `docs/ARCHITECTURE.md` and `docs/overlaps.md`.

## What changed, and where it comes from

Kuri - LPZ is built on LPZ Framegen (Lilpez), with the FPS-unlock work of gk-lpz / HSgod's FPS Unlocker and a coexistence layer for VI-Patch; the image filter, tabbed menu, presets, counter and the rest are new. The full list of changes, the files they touch and how to re-apply them on a newer LPZ or VI-Patch is in [`docs/PORTING.md`](docs/PORTING.md).

An experiment to sharpen only the real frames inside the generator was removed because it broke the picture; the independent filter replaces it.

## Install

1. Jailbroken PS5 with an ELF loader (`elfldr` / Payload Manager). Game: `PPSA38500`, `v01.002.001`.
2. Load `Kuri-LPZ.elf` **before** starting the game, ideally from autoload. It stays resident and notifies you with the settings address.
3. Open the web page or the in-game menu to configure. Settings are saved in `/data/lpz/config.txt`; logs are in `/data/lpz/*.txt`.
4. Loading a newer `Kuri-LPZ.elf` later replaces the running one (see *Hot reload* above). The first time you move from a build without hot reload, restart the console once.

VI-Patch, if you use it, is loaded separately as usual.

## Building

Requires the [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) and a POSIX shell.

```sh
sh tools/build_all.sh        # runs the checks and writes build/Kuri-LPZ.elf
```

The image-filter and counter shaders are pre-built into `source/mihawk/fx_k.h` and `overlay2_k.h`. To regenerate them: `cd tools/fx && npm i @webgpu/glslang && node build_fx.mjs && node build_ov.mjs` (uses LPZ's `builder/lpz_psbc.js`).

## Known limitations

- **FPS unlock + frame generation only works well at 120 Hz.** At 60 Hz every generated frame competes with the real ones for the same display queue and buffers (found with a simulation, not confirmed on hardware), so the game gets held at 30 real FPS (frame generation fills to 60). Use the 120 Hz presets for unlocked FPS with frame generation, or the 60 Hz presets (no unlock) on a 60 Hz TV.

- In HDR the image filter does sharpening only (no color), and is untested there. It is not available with resolution "Off" (those modes have no Guard pipe).
- Sharpen can add visible noise on a game image that is already upscaled; use a lower level.
- Only `PPSA38500 v01.002.001` is supported.

## Credits

This project stands on other people's work. Please go and star their repositories.

- **[LPZ Framegen](https://github.com/Lilpez/LPZ-Framegen)** by **Lilpez**: the payload architecture, display-buffer hook, frame-generation pipeline, Guard, in-game menu and web page that everything here is built on (GPL-3.0-or-later).
- **[MihawkGen](https://github.com/mihawk-99/PS5_MihawkGen)** by **Mihawk**: the neural frame generator and weights (GPL-3.0-or-later; see `third_party/MihawkGen-LICENSE.md`).
- **[gk-lpz](https://github.com/gangouskhan/gk-lpz)** by **gangouskhan**: the fork whose FPS-unlock approach was ported here.
- **[GTA VI FPS Unlocker](https://github.com/HSgod/ps5-fpsunlocker-gta6)** by **HSgod**: the research on the 30 FPS cap, frame timing, render resolution, 120 Hz and the close-game fix. Contributors named there: **armanate** (runtime payload architecture), **OverkillLabs3**, **Criminai**, **Eizovoid** (the `CE-108255-1` close-game lead) and **illusionyy** (HDMI 120 Hz negotiation).
- **[VI-Patch](https://github.com/ZiZc3/VI-Patch)** by **ZiZc3**: the patch set this project is designed to coexist with. Not included. Its credits include illusionyy's [PS Patch System](https://github.com/illusionyy/ps-patch-system), Eizovoid, idarius, TaPiOn-, OverkillLabs3 and others listed in its README.
- **[leomars32012-cyber](https://github.com/leomars32012-cyber)**: game patch locations (resolution scale, motion blur, shadows, volumetrics, vignette, close and weather fixes) credited by LPZ. No code from that project is included.
- **thegl0w**: the idea of "one LPZ at a time". **Sword** ([ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg)), **Darkatek7** and **danzig666**: ideas and HDR findings credited by LPZ.
- **AMD FidelityFX FSR 1 (RCAS)**: the sharpening pass of the FSR mode (MIT).
- **[opengnm-psbc](https://github.com/PS4-OpenGNM/opengnm-psbc)** (MIT) on **Mesa** (MIT): the shader compiler used by LPZ's builder, which I reused to compile the image filter and the counter.
- **Inter** font by The Inter Project Authors (SIL Open Font License 1.1; `third_party/Inter-LICENSE.txt`).
- **[ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk)** and the PS5 homebrew community.
- **Lossless Scaling** is a product of THS and is not part of this project.

## License

Kuri - LPZ is free software, released under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`), the same license as LPZ Framegen. The `LICENSE` file is the unmodified GPL text, and the files added by this fork carry an `SPDX-License-Identifier: GPL-3.0-or-later` header. No warranty. This project is not affiliated with Rockstar Games, Sony or any of the authors above.
