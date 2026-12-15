# Games for Pebble — Agent Instructions

## Project Overview

This is **pebble-games** (*Games for Pebble*), a multi-game Pebble smartwatch watchapp written in C using the Pebble SDK (**SDK 4.44**, `pebble-tool` **5.4.0**). It includes Chess, Blackjack, 2048, Decrypt, Solitaire, Food, and Tennis.

## Agent Skill

The official Pebble agent skill is installed at `.agents/skills/pebble-watchface/SKILL.md` (symlinked at `.claude/skills/pebble-watchface`). When building, modifying, or visually verifying Pebble watchapps or watchfaces, read `.agents/skills/pebble-watchface/SKILL.md` and follow its workflow.

## Supported Platforms

The app targets all 7 Pebble watch models (`targetPlatforms` in `package.json`):
- `aplite` (Pebble Classic — 144x168 rect, B&W)
- `basalt` (Pebble Time — 144x168 rect, 64-color)
- `chalk` (Pebble Time Round — 180x180 round, 64-color)
- `diorite` (Pebble 2 — 144x168 rect, B&W)
- `emery` (Pebble Time 2 — 200x228 rect, 64-color)
- `flint` (Pebble 2 Duo — 144x168 rect, B&W)
- `gabbro` (Pebble Round 2 — 260x260 round, 64-color)

> **Note:** The vendored Pebble skill (`.agents/skills/pebble-watchface/SKILL.md`) lists `flint` as 64-color. That is wrong: `flint` is `PBL_BW` (monochrome), like `aplite` and `diorite`. Treat this list as authoritative.

Alloy (embedded JavaScript) projects run on `emery` and `gabbro` only. Because this app targets all platforms, it is written in C.

## Commands

```bash
# Build the app for all platforms
pebble build

# Clean build artifacts
pebble clean

# Install the app on a specific emulator
pebble install --emulator emery

# Screenshot the running emulator
pebble screenshot --scale 6 --no-open --emulator emery screenshot.png

# Screenshot all target platforms
pebble screenshot --no-open --all-platforms
```

If you need more information on the `pebble` command or a sub-command, append `--help`.

## Verify Your Work

After every change, build, install, inspect the screenshot, and check logs. Do not stop at a successful build.

```bash
pebble build
pebble install --emulator emery --logs   # streams APP_LOG output; Ctrl-C once the app is up
pebble screenshot --scale 6 --no-open --emulator emery screenshot.png   # then view screenshot.png
pebble emu-button click select --emulator emery                          # drive the app
pebble screenshot --scale 6 --no-open --emulator emery screenshot.png   # check the new state
```

`pebble logs --emulator emery` streams until Ctrl-C, so run it in a second terminal or in the background while interacting with the app, and stop it before moving on. Only keep a log connection open (`pebble logs`, `--logs`) while you actually need its output — on a physical watch (`--phone` / `--cloudpebble`), an open log stream keeps Bluetooth active and drains battery.

If the emulator gets into a bad state (wrong app, install timeout, crash dialog), reset it with:

```bash
pebble kill && pebble wipe
```

Repeat with `--emulator <platform>` for each platform in `targetPlatforms` in `package.json`. Round displays (`chalk`, `gabbro`) and smaller screens (`aplite`, `diorite`) need their own visual check.

### Headless Environments

In environments without a window server (headless Linux, Docker, CI), add `--vnc` to **all commands that interact with the emulator**:

```bash
pebble install --emulator emery --vnc
pebble screenshot --vnc --scale 6 --no-open --emulator emery screenshot.png
pebble emu-button --emulator emery --vnc click select
```

## Project Structure

```
src/             - C source and header files for all games, menus, settings, and instructions
resources/       - Icons, piece bitmaps, and raw data/instruction text files
package.json     - Pebble app metadata, resources, and targetPlatforms
wscript          - Pebble SDK waf build configuration
```

## SDK Documentation

Pebble SDK docs: https://developer.repebble.com/llms.txt. Fetch the `.md` version of any page before using an API.

- **Index of all pages**: https://developer.repebble.com/llms.txt
- **Symbol index (C & PebbleKit JS)**: https://developer.repebble.com/api-index.json
- **Markdown pages**: Append `.md` to any documentation URL (e.g. `https://developer.repebble.com/guides/events-and-services/buttons.md`).
- **SDK 4.44 notes**:
  - Manifest Version 2 is the default; any PebbleKit JS network/location/timeline/microphone access must be declared in `usesPermissions` (`pebble convert-manifest`).
  - The timeline web API is no longer available; use local pins instead (`https://developer.repebble.com/guides/pebble-timeline/timeline-local-pins.md`).

## Emulator Button Control

```bash
# Click a button (press and release)
pebble emu-button click select --emulator emery

# Long press (e.g., 2 seconds to exit app)
pebble emu-button click back --duration 2000 --emulator emery

# Repeat clicks (e.g., scroll down 5 times)
pebble emu-button click down --repeat 5 --emulator emery
```

**Actions:** `click`, `push`, `release`  
**Buttons:** `back`, `up`, `select`, `down`

## AI Code Review Guidelines

- Whenever making UI changes, run `pebble screenshot --scale 6 --no-open` and visually inspect the screenshot.
- Check memory usage on `aplite` (24 KB RAM limit) after adding features or assets.
- Verify no elements are cropped or misaligned on both rectangular (`aplite`/`basalt`/`emery`) and round (`chalk`/`gabbro`) displays.
