# Elite Agent for three Acorn machines

One optional download serves BBC Master, Model B and Acorn A3000 on Pimoroni Presto. The firmware chooses one child at boot. C64 and Spectrum leave the plugin installed and inactive.

## Install

1. Save progress and keep a copy of your previous plugin. Update to [RP2350 8-bit Retro v0.9.14](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.14) or firmware that accepts **0x105** packages and A3000 splash callbacks. Older installers can erase the slot before rejecting this file.
2. On an Acorn machine, open **Plugin → Install plugin** in the Presto web interface and select `elite-agent.bin`. On A3000, wait for the desktop and close any menus first. Leave power connected through the progress display and restart. One installation replaces the single shared slot. Use the same panel for removal.
3. On BBC, load a supported Elite build and allow five seconds for identification and startup. See [BBC compatibility](../dual/README.md). On A3000, use a writable copy of your disc. R52a-HD2 starts the recognised ELITE.ADF automatically even when drive 4 is mounted.

## B71b Guard on the A3000

The package includes the PilotLog reader and B71b-log pilot. Classic uses saved visits to break repeated patrol loops. PilotLog carries route timing and combat points across reloads. The two BBC payloads are unchanged from B70.1 Guard.


Before a docked departure to a destination outside the last 20 visits, the pilot requests System Data. It checks the heading in video memory before starting the ten-second timer. If the page fails to appear it can retry twice, then skips the preview. The web panel shows pages seen, retries and misses.

The pilot returns to F8 to check the destination, intended route and available fuel before launch. A persistent mismatch stops the pilot with **Check course**. Game Over plays at normal speed and automatic turbo can resume during reload.

## A3000 equipment purchases

B71b Guard retains the fix for missed equipment selections at Leesti and Zaonce. Before confirming a purchase, the pilot checks that Equip Ship is open and that the highlighted row and item details agree. A refused button press or a missed selection that leaves Fuel highlighted can be retried up to twice per order. Once the game input queue accepts confirmation, the pilot checks the installed equipment and the exact change in credits. It stops if the outcome is uncertain.

The separate **B71b Guard** package is 867,080 bytes with SHA-256 `a41a63ba9fd4b0156d87fc5e72f9a45ae8a7f957d2028ebc81b6d9b174e67ff7`. The BBC pilots wait for a confirmed load before trading or saving. The shared version string remains `bbc-auto-20261215`. Use the hash to identify the exact download.

Run the A3000 regression tests from the repository root without a ROM or disc image.

```sh
bash tests/a3000.sh
```

## Rebuild and verify

Use Bash, patch, Python 3, Arm GNU 14.2.rel1 on PATH and Pico SDK 2.2.0 at PICO_SDK_PATH. Run from the repository root.

```sh
bash presto/app/trio/build.sh
python3 presto/app/trio/verify.py presto/app/build/trio/elite-agent.bin
```

The wrapper builds the BBC pair locally. It verifies the pinned BBC digest before adding the A3000 payload at offset 0xb7000. A changed compiler or BBC build needs a new layout and identity review. The default single-machine and dual BBC build entry points remain available.

GitHub builds a separate Linux artifact with `--source-rebuild` passed to both commands. Use this mode only for a fresh source build. It checks the linked BBC symbols, memory layout, package and child CRCs, identities, fixed offsets and A3000 digest. Linux produced different BBC bytes from the Mac reference. The default commands require the pinned hashes for this revision. The published R40.5 Splash binary predates the equipment change.

The existing BBC code and splash retain their upstream notices. The A3000 pilot and firmware interface files carry their own notices, including [GPLv3](COPYING). The A3000 child uses the existing Presto splash and synthesises its docking tunes from note data. No ROM, disc image or recorded audio is required for packaging. Keep third-party notices with redistributed components.
