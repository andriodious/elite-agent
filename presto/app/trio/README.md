# Elite Agent for three Acorn machines

One optional download serves BBC Master, Model B and Acorn A3000 on Pimoroni Presto. The firmware chooses one child at boot. C64 and Spectrum leave the plugin installed and inactive.

[Download B97 Calm](https://github.com/andriodious/elite-agent/releases/tag/acorn-b97-calm) · [Manoeuvres and flight checks](../../../docs/B97.md) · [Previous B96 release](https://github.com/andriodious/elite-agent/releases/tag/acorn-b96-explorer)

Install **elite-agent.bin** (882,768 bytes). Its SHA-256 is
`12bec221ec2b104e71aa89c33a3d5acd58b36d0edcb57f88e1e35eacab193f5a`.
The shared plugin label remains `bbc-auto-20261215`. On the A3000, look for `Classic B97-log pursuit` in the combat pilot field, including when the pilot style is Explorer.

## Install

1. Save progress and keep a copy of your previous plugin. Update to [RP2350 8-bit Retro v0.9.14](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.14) or firmware that accepts **0x105** packages and A3000 splash callbacks. Older installers can erase the slot before rejecting this file.
2. On an Acorn machine, open **Plugin → Install plugin** in the Presto web interface and select `elite-agent.bin`. On A3000, wait for the desktop and close any menus first. Leave power connected through the progress display and restart. One installation replaces the single shared slot. Use the same panel for removal.
3. On BBC, load a supported Elite build and allow five seconds for identification and startup. See [BBC compatibility](../dual/README.md). On A3000, use a writable copy of your disc. R52a-HD2 starts the recognised ELITE.ADF automatically even when drive 4 is mounted.

## B97 Calm on the A3000

Select **Enable flourishes** to let the pilot check a passing ship in the rear view or roll after a clean shot. The pilot can attempt one optional move per leg. It keeps the forward view when both shields are down and energy is critically low. Select **Disable flourishes** to return to normal behaviour. The setting resets to off on restart.

See [flight checks and scoring limits](../../../docs/B97.md). B97 retains the existing PilotLog format and [B96 chart correction](../../../docs/B96.md). No new firmware interface is required.

## Explorer chart recovery

If a click selects a neighbouring star on the local chart, Explorer can try once more while docked. It moves the pointer two pixels away from the mistaken selection. It checks the intended destination, coordinates, distance and fuel before departure. A second mismatch leaves the ship docked. The panel reports **Chart retries** after the first retry and **Chart target** while checking a selection or after a chart stop.

A saved B94 or B96 commander can resume directly. If you were stopped at **Check chart selection**, verify that the commander is docked and the disc has finished saving before installing.

## Flight and combat

The pilot combines pitch and roll to track moving opponents and compensates for mouse damping. Classic can carry cargo on existing patrols to fund replacement electronic countermeasures. The directional Interceptor can briefly take over steering when a shield fails.

On chart one, the first confirmed save at Elite switches Jameson to Explorer. A live score of 9,800 alone leaves the pilot in its current role. Loading a previously saved Elite commander also enables exploration. Once the change has been recorded, the pilot respects subsequent manual style choices. Explorer seeks new systems and can revisit a known one to reach unexplored space.

Before a docked departure to a destination outside the last 20 visits, the pilot requests System Data. It checks the heading in video memory before starting the ten-second timer. If the page fails to appear it can retry twice, then skips the preview. The web panel shows pages seen, retries and misses.

The pilot returns to F8 to check the destination, intended route and available fuel before launch. A persistent mismatch stops the pilot with **Check course**. Game Over plays at normal speed and automatic turbo can resume during reload.

## A3000 equipment purchases

The pilot checks equipment selections at Leesti and Zaonce. Before confirming a purchase, the pilot checks that Equip Ship is open and that the highlighted row and item details agree. A refused button press or a missed selection that leaves Fuel highlighted can be retried up to twice per order. Once the game input queue accepts confirmation, the pilot checks the installed equipment and the exact change in credits. It stops if the outcome is uncertain.

The BBC pilots continue to wait for a confirmed load before trading or saving. All three machines now share a single copy of the splash artwork.

Run the A3000 regression tests from the repository root without a ROM or disc image.

```sh
bash tests/a3000.sh
```

## Rebuild and verify B97

Use Bash, patch, Python 3, Arm GNU 14.2.rel1 on PATH and Pico SDK 2.2.0 at PICO_SDK_PATH. Run from the repository root.

```sh
bash presto/app/trio/build.sh
python3 presto/app/trio/verify.py presto/app/build/trio/elite-agent.bin
python3 tests/verify_trio.py presto/app/build/trio/elite-agent.bin
```

The wrapper links the A3000 child at slot offset `0xa8000` and embeds the PilotLog reader. It then links both BBC children to the shared splash, assembles the complete image and checks its SHA-256 against the pinned B97 build. The complete package is `presto/app/build/trio/elite-agent.bin`. The intermediate children depend on that layout. Standalone and dual BBC builds retain their own entry points.

The linker scripts fix the order of the maths routines because the Arm GNU libraries on Linux and macOS store them in a different order. GitHub Actions checks the complete image against the same SHA-256 as the Mac build. Use the default verifier for B97. To check a B96 or B94 download, use `--legacy-b96` or `--legacy-b94` respectively. The optional `--source-rebuild` flag allows developers to test modified BBC builds while still checking the exact A3000 digest, headers, CRCs, layout, callbacks and reader manifest. Add `--legacy-b71b` only to check the previous B71b Guard release.

The existing BBC code and splash retain their upstream notices. The A3000 pilot and firmware interface files carry their own notices, including [GPLv3](COPYING). The A3000 child uses the existing Presto splash and synthesises its docking tunes from note data. No ROM, disc image or recorded audio is required for packaging. Keep third-party notices with redistributed components.
