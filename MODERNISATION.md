# Games for Pebble — Modernisation Plan

> Technical audit and PR-sized modernisation roadmap for **pebble-games** (*Games for Pebble*) on **Pebble SDK 4.44** (`pebble-tool` 5.4.0), targeting all 7 platforms (`aplite`, `basalt`, `chalk`, `diorite`, `emery`, `flint`, `gabbro`).

---

## 1. Overlooked Issues & Current State Audit

### A. Critical Bugs, Memory Safety & Timer Issues

| File & Lines | Severity | Issue |
|---|---|---|
| `src/textHandler.c:125,143,159` | **Critical (Use-After-Free)** | `instruction_text_ptr` is `malloc`'d (L125), passed to `text_layer_set_text()` (L143), and **immediately `free()`d on L159** inside `instruction_window_load()`. `TextLayer` stores the pointer without copying, so every redraw reads freed heap memory. Must free in `instruction_window_unload()`. |
| `src/textHandler.c:71-81,103-113` | **High (B&W Bug)** | `case SOLITAIRE:` is wrapped inside `#if defined(PBL_COLOR)`. On B&W platforms (`aplite`, `diorite`, `flint`), Solitaire is in the menu (`pebble-games.h:13`), so selecting **Solitaire → Instructions** falls through to `RESOURCE_ID_PEBB_GAMES_ABOUT` and shows the About text. |
| `src/textHandler.c:127` | **Medium** | `resource_load(rh, ..., MAX_CHARS)` reads up to 350 bytes without reserving a trailing `'\0'` byte (`chess-instructions.txt` is 322 bytes; `PebbGames.txt` is 314 bytes). |
| `src/decrypt.c:200-202` | **Critical (State Corruption)** | Inside `draw_decrypt()` (the layer `update_proc`), when `win == 1 \|\| lose == 1`, lines 200–202 overwrite `target[0..5] = rand() % NUM_COLORS` on **every redraw**. Any redraw scrambles the revealed answer and retroactively corrupts all previous rows' feedback pegs (recomputed from `target` at L163–164). |
| `src/decrypt.c:254-269` | **High (Uninitialized Heap / Stale State)** | `decrypt_load()` `malloc`s `guesses` and `current_guess` and calls `init_target()`, but never calls `reset()`. Re-entering Decrypt leaves `no_guesses`, `current_guess_no_chosen`, `win`, and `lose` stale and reads uninitialized `malloc` memory. |
| `src/chess.c:213-229,238-277,283-318,369-400,623-625` | **Critical (Out-of-Bounds Reads)** | `generate_pawn_threaten`, `generate_knight_threaten`, `generate_bishop_threaten`, and `generate_rook_threaten` call `get_piece_at_position(state, x±..., y±...)` **before** checking `is_valid()` / bounds. `generate_pawn_threaten:224` checks `is_valid(x, y+1)` instead of `is_valid(x, y-team)`. `find_pawn_value:623-625` has no bounds check. |
| `src/chess.c:584` | **High (Logic Bug)** | `move(state, ...)` checks `get_piece_at_position(board_state, ...)` instead of the passed-in `state` when handling castling, corrupting minimax `temp_state` evaluations. |
| `src/chess.c:744-755,766,784,848-850,1201-1203` | **High (Chess AI/Rules)** | `find_move()` uses magic sentinel `score = 1234` for "uninitialized" (collides with real scores and returned on checkmate/stalemate); `move_count == 1` hardcodes Black's reply `d7-d6` without legality check; stalemate is declared a win instead of a draw; `chess_reset()` (L1235–1260) forgets `team_won = 0`, leaving `"WHITE WINS"`/`"BLACK WINS"` stuck on screen after reset. |
| `src/chess.c:1272` & `src/settingsRadioHandler.c:95` | **High (Settings Bug)** | Both check `persist_exists(CHESS_BOARD_STATE_KEY)` instead of `persist_exists(CHESS_DIFFICULTY_KEY)` before reading `CHESS_DIFFICULTY_KEY`. Changing Chess difficulty before ever saving a Chess board silently fails to load. |
| `src/tennis.c:191-197` | **High (Broken Feature)** | `pause()` has an empty `if (paused == 0) { }` block — pressing Select **cannot pause Tennis**. |
| `src/tennis.c:233-237` & `src/food.c:252-258` | **High (Timer Crash / Battery)** | Neither `tennis_window_unload()` nor `food_window_unload()` cancels its `AppTimer`. Cancelling only happens in the Back button handler (which also calls `reset()`/`reset_game()` first, scheduling a timer only to cancel it). If unloaded via system pop or app exit, the 40ms/200ms timer fires on a destroyed `Layer` → crash. |
| `src/food.c:45,53-59,104-107` | **High (Heap Overflow & Recursion)** | `check_if_in_player()` loops `x_pos[l] > -1` with no `l < MAX_PLAYER_LENGTH` (99) guard; reaching length 99 writes `x_pos[99]` out of bounds. `generate_food()` uses unbounded recursion and `rand()` is never seeded (`srand` missing in `food.c` and `tennis.c`). |
| `src/blackjack.c:169-177,216-219,380-412` | **High (Timer Race & Stale State)** | `down_handler()` does not check `if (person_done == 1) return;` — repeated Down clicks register multiple concurrent `dealer_decide` timers, awarding multiple scores and risking `dealer[11]` overflow. `blackjack_window_load()` does not reset `person_done`, `dealer_show`, `person_size`, `dealer_size`, `deck_size` on re-entry; exiting mid-round leaves buttons dead on re-entry. Ties award the win to the dealer instead of pushing (L169–177). |
| `src/solitaire.c:364-368` | **Medium (Invalid Selection)** | Moving the last card off a pile leaves `selected_row` pointing to an empty pile; pressing Select enters `SELECTING_CARD` with an invalid `selected_card` index. |
| `src/2048.c:29,183-219,259` & `src/decrypt.c:247` | **Medium** | (1) 2048 vertical offset uses `(size.w - WIDTH)/2` instead of `(size.h - WIDTH)/2` (pinned to top on rect screens). (2) `srand(time(NULL))` called on every `add_new_number()`. (3) No game-over or 2048 win detection. (4) `text[5]` breaks for tiles `>= 16384`. (5) `window_stack_pop(s_2048_window)` and `window_stack_pop(s_decrypt_window)` pass `Window*` to a `bool animated` parameter. |
| Multiple game `.c` files | **Low (UB / Perf)** | Click handlers declared `static void handler()` instead of `(ClickRecognizerRef, void *)`; `chess.c:172-180` performs 64 individual 2-byte flash reads in `init_board_state()` instead of one 128-byte `resource_load()`. |

---

### B. Hardcoded Screen Dimensions & Multi-Platform Layout Issues

Every game hardcodes 144×168 (rect) and/or 180×180 (round) assumptions, causing **under-utilisation on `emery` (200×228) and `gabbro` (260×260)** and **clipping/misalignment on `chalk` (180×180)**:

- **`src/chess.c:6-14,913-935,1057,1060`**: `WIDTH` hardcoded to `136` (rect) / `120` (round); piece sprites hardcoded `15×15`; `"WHITE WINS"`/`"BLACK WINS"` hardcoded at `GRect(0, 72, 144, 30)` (off-center on `chalk`, `emery`, `gabbro`).
- **`src/2048.c:5-9,183-220`**: `WIDTH` hardcoded to `140` (rect) / `130` (round); uses `size.w` for Y offset. Tiny on `emery`/`gabbro`.
- **`src/solitaire.c:13-35,556`**: `WIDTH 144 / HEIGHT 168 / CARD_WIDTH 19` (rect) and `132×132 / CARD_WIDTH 17` (round); `max_height = 168 - CARD_HEIGHT` (L556) ignores `size.h` (clips on `chalk`, wastes vertical space on `emery`/`gabbro`).
- **`src/blackjack.c:6-19`**: `CARD_WIDTH 20, CARD_HEIGHT 40`, `CENTER_MARGIN` hardcodes `168/2 - ...` (L16).
- **`src/decrypt.c:16-37`**: `WIDTH 80/75, HEIGHT 120, LEFT_MARGIN 10/25, TOP_MARGIN 5/20, COLORS_WIDTH 144` — board is pinned to top-left on `emery` (200×228) and `gabbro` (260×260).
- **`src/food.c:16-22,231`**: `FRAME_WIDTH 120`, `BORDER = 72 - 60` (assumes 144w) or `90 - 60` (assumes 180w); `"End"` text hardcoded at `GRect(52, 62, 40, 20)` — off-center on `chalk`, `emery`, `gabbro`.
- **`src/tennis.c:5,15-27,57,61`**: `HEIGHT 100`, `WIDTH 144/160`, `TOP_MARGIN = (180 - HEIGHT)/2` (assumes 180h on round). Score Y is `HEIGHT + SCORE_MARGIN` (110) **without adding `TOP_MARGIN`** — on `chalk` (`TOP_MARGIN = 40`), scores render *inside* the court (`y=40..140`).
- **`src/textHandler.c:5-33,139`**: `SCROLL_WIDTH 100` and hardcoded `*_HEIGHT` per game instead of `bounds.size.w` and `text_layer_get_content_size()`.

---

### C. `PBL_COLOR` vs B&W (`aplite` / `diorite` / `flint`) & RAM Headroom

| Platform | Display | Hardware Extras | RAM / Bin Limit | Current `.bin` | Chess & Decrypt? |
|---|---|---|---|---|---|
| `aplite` | 144×168 `PBL_BW` | Compass | **24 KiB** / 64 KiB | 16,114 B | Excluded (justified by 24 KiB RAM) |
| `diorite` | 144×168 `PBL_BW` | Mic, Health | **64 KiB** / 64 KiB | 16,114 B | **Excluded unnecessarily** |
| `flint` | 144×168 **`PBL_BW`** | Mic, Health, **Speaker** | **64 KiB** / 64 KiB | 16,220 B | **Excluded unnecessarily** |
| `basalt` | 144×168 `PBL_COLOR` | Mic, Health | 64 KiB / 64 KiB | 27,334 B | Included |
| `chalk` | 180×180 `PBL_COLOR` | Mic, Health | 64 KiB / 64 KiB | 27,438 B | Included |
| `emery` | 200×228 `PBL_COLOR` | **Touch, Speaker, RGB Backlight** | **128 KiB** / **128 KiB** | 27,436 B | Included (~100 KiB free) |
| `gabbro` | 260×260 `PBL_COLOR` | **Touch** | **128 KiB** / **128 KiB** | 27,544 B | Included (~100 KiB free) |

- **Note on `flint`**: Pebble 2 Duo (`flint`) is **`PBL_BW`** (monochrome), not 64-color (`AGENTS.md` should be corrected accordingly).
- **Unlocking Chess on `diorite` & `flint`**: Because Chess is gated on `#if defined(PBL_COLOR)`, both `diorite` and `flint` lose Chess despite having **64 KiB RAM** — and `chess.c` *already contains complete B&W rendering code* (`#else` branches at L58–72, 116–130, 148–162, 890–893, 937–1003, 1023–1050) that is currently dead code. Gating Chess on `#if !defined(PBL_PLATFORM_APLITE)` restores Chess on `diorite` and `flint` while keeping `aplite` safe at ~16.1 KB / 24 KB. (Decrypt is color-based Mastermind, so keeping it `PBL_COLOR` — or adding shapes/letters for B&W — is a deliberate product choice.)

---

### D. Dead Code & Repo Hygiene

- **Tracked build/stale files in git**: `.lock-waf_darwin_build`, `.lock-waf_linux2_build`, `build/games.pbw` (stale 104 KB binary explicitly un-ignored by `!build/games.pbw` in `.gitignore:2`), `jshintrc` (unused), 22 legacy 2015 screenshots in `screenshots/`, and unreferenced `resources/data/diamonds.png`.
- **Untracked local dir**: `.venv/` is not in `.gitignore`.
- **Dead code / compiler warnings**:
  - `menuHandler.c:10-32,68-85`: unused `s_about_*`, `about_text_ptr`, `CHAR_NUM`, `HEIGHT`, `ICON_SIZE`, commented `draw_menu()`.
  - `instructionHandler.c:19-25,44-45`: identical `#if PBL_COLOR`/`#else` macros, unused `instruction_icon`, `settings_icon`.
  - `solitaire.c:48,56,535,623-625`: unused `draw_pile_num`, `num_pile_resets`, `num_not_shown`; noisy `APP_LOG` loop on load.
  - `2048.c:18,20,56-60`: unused `set_board_state()`.
  - `chess.c:37,555,571`: unused `MAXIMUM_MOVES`, `temp_possible_moves` (wasted 128 B stack in `generate_moves`), `canMove`.
  - `cards.c:47-51`: unused `print_deck()`.

---

## 2. New PebbleOS / SDK 4.44 Features That Add Value

1. **Touch Screen API (`PBL_TOUCH` — `emery`, `gabbro`)**:
   - **Menus & Instructions**: Call `app_touch_navigation_enable(true)` so `MenuLayer` and `ScrollLayer` gain native touch scrolling and tap selection immediately.
   - **Chess**: Direct tap-to-select piece + tap destination square (eliminating the slow 3-step X → Y → move-cycle button flow), while keeping buttons functional.
   - **2048**: Swipe gestures (Up/Down/Left/Right) via `touch_service_subscribe()`, replacing the awkward Back-button = Left / Long-Press-Up = Exit workaround on touch watches.
   - **Solitaire**: Tap stock pile to draw, tap a card to select, tap destination column/foundation (or double-tap to auto-send to foundation).
   - **Blackjack**: Tap top/bottom zones or on-screen Hit/Stand affordances.
   - **Decrypt**: Tap color circles directly to add a peg; swipe left or tap last peg to backspace.
   - **Food / Tennis**: Drag vertically to position the Tennis paddle smoothly; swipe/tap quadrants to steer Food.
2. **Speaker API (`PBL_SPEAKER` — `flint`, `emery`)**:
   - Subtle, toggleable retro chiptune SFX via `speaker_play_tone()` / `speaker_play_notes()` (paddle bounce, tile merge, piece capture, food pickup, win/game-over jingles), guarded by `#if defined(PBL_SPEAKER)` and a global Sound setting.
3. **RGB Backlight (`PBL_RGB_BACKLIGHT` — `emery`) & Haptics (`vibes_*` — all platforms)**:
   - Brief `light_set_color()` cue on `emery` (e.g., green on win, red on bust/checkmate/game-over, restoring via `light_set_system_color()`) paired with toggleable `vibes_short_pulse()` / `vibes_double_pulse()`.
4. **`UnobstructedArea` (Quick View) & `ContentSize`**:
   - Subscribe to `unobstructed_area_service_subscribe()` so real-time games (Food, Tennis) auto-pause or reflow cleanly when a Quick View notification slides up.
   - Respect `preferred_content_size()` in menus and instruction text (`textHandler.c`).
5. **128 KiB Binary & RAM Headroom (`emery`, `gabbro`)**:
   - Currently using only ~27.5 KB of 128 KB. Room for higher-resolution `~emery`/`~gabbro` chess piece and card suit sprites (`~24×24`) and a stronger Chess AI (alpha-beta pruning + piece-square tables at depth 3–4).

---

## 3. High-Value Product & UX Improvements

- **Unified Pause & Game Over UX**: Consistent pause/game-over overlays with clear restart & exit hints (fixing Tennis pause, 2048 game-over detection, and Chess reset).
- **High Scores & Stats Persistence**: Save 2048 score + best score, Food high score, Decrypt win streak/best guesses, Solitaire wins, and Chess W/L record via `persist_*`.
- **2048**: Display current score & best score above/below the centered grid; add 1-step Undo.
- **Chess**: Show a `"Thinking..."` indicator and run the AI via a short `AppTimer` so the player's move renders immediately; highlight the last move made; show `"CHECK"`; add alpha-beta pruning so Hard mode is faster and stronger.
- **Solitaire**: Add Draw-1 vs Draw-3 setting, auto-complete when all cards are face-up, and fix empty-pile selection.
- **Blackjack**: Proper Push on tie, Blackjack 21 banner, and Hit/Stand result feedback before dealing the next hand.
- **Decrypt**: Persist in-progress game, display remaining guesses, and offer 4-peg (classic Mastermind) vs 6-peg difficulty.
- **Settings**: Expand `settingsHandler.c` (and optionally add a Clay phone-side config page) for Sound On/Off, Haptics On/Off, Chess Difficulty, Solitaire Draw-1/Draw-3, and Tennis/Food speed.

---

## 4. Architecture, Tooling & Release Readiness

- **Deduplication**: Extract shared card rendering (`draw_card`) and suit bitmap management from `blackjack.c` and `solitaire.c` into `cards.c/h` (removing `blackjack.c`'s duplicate `shuffle()`).
- **Project Layout**: `wscript` already globs `src/**/*.c`, so migrating `src/*.c` → `src/c/*.c` aligns with modern Pebble SDK 4.x layout (and leaves room for `src/pkjs/` if Clay settings are added).
- **Dynamic Layout Abstraction**: Replace hardcoded `WIDTH`/`BORDER`/`TOP_MARGIN` macros with runtime calculations from `layer_get_bounds(layer)` (accounting for `PBL_IF_ROUND_ELSE` inscribed square `size.w * 707 / 1000`).
- **Visual Verification & Store Assets**:
  - Use `pebble screenshot --no-open --all-platforms` + `pebble emu-button` to capture every game across all 7 platforms, replacing the 2015 screenshots.
  - Generate store icons & preview GIFs using `.agents/skills/pebble-watchface/scripts/` before `pebble publish`.

---

## 5. Prioritised, PR-Sized Roadmap

### P0 — Critical Bugs, Memory Safety & Repo Hygiene
1. **PR 1: Repo Hygiene & Build Cleanup**
   - Remove tracked `.lock-waf_*`, `build/games.pbw`, `jshintrc`, unreferenced `resources/data/diamonds.png`; update `.gitignore` (`.venv/`, `.lock-waf_*`, `build/`); correct `flint` to B&W in `AGENTS.md`.
2. **PR 2: Fix Critical Memory, Timer & State Bugs**
   - `textHandler.c`: Fix use-after-free (move `free()` to `unload`), fix `SOLITAIRE` instructions `#ifdef` on B&W, guarantee null-termination, use `text_layer_get_content_size()`.
   - `decrypt.c`: Remove `target` randomization from `draw_decrypt()`, call `reset()` in `decrypt_load()`.
   - `tennis.c` & `food.c`: Cancel `AppTimer` in `*_window_unload()`, fix Tennis `pause()`, bound-check `food.c` `MAX_PLAYER_LENGTH`, seed `rand()` in both.
   - `blackjack.c`: Guard `down_handler()` with `person_done`, reset round state in `blackjack_window_load()`, handle Push on tie.
   - `settingsRadioHandler.c` & `chess.c`: Fix `persist_exists(CHESS_DIFFICULTY_KEY)`, fix `chess_reset()` `team_won = 0`, fix `window_stack_pop(true)` in `2048.c` & `decrypt.c`, fix click handler prototypes.
3. **PR 3: Chess Engine Correctness & Safety**
   - Fix OOB array reads in all `generate_*_threaten()` and `find_pawn_value()`, fix `move()` castling `state` vs `board_state` bug, replace `1234` sentinel with proper `INT16_MIN`/`INT16_MAX` + `has_move` flag, use a single `resource_load()` in `init_board_state()`, distinguish stalemate from checkmate.

### P1 — Multi-Platform Scaling & SDK 4.44 Modernisation
4. **PR 4: Enable Chess on `diorite` & `flint` (B&W 64 KiB)**
   - Change Chess compile guard from `PBL_COLOR` to `!defined(PBL_PLATFORM_APLITE)`, verify B&W piece contrast on `diorite` and `flint` emulators, verify `aplite` stays safely under 24 KiB RAM.
5. **PR 5: Dynamic Screen Layout for Chess (revisiting `new-pebble` WIP)**
   - Complete the `new-pebble` branch's dynamic board sizing for `emery` (200×228) and `gabbro` (260×260) using top-level `static` helpers (replacing GCC nested functions), fix win-banner centering, and add hi-res `~emery`/`~gabbro` piece bitmaps.
6. **PR 6: Dynamic Screen Layouts for Remaining 6 Games**
   - Compute board/card/court geometry from `layer_get_bounds()` in `2048.c`, `solitaire.c`, `blackjack.c`, `decrypt.c`, `food.c`, and `tennis.c` (fixing Tennis `chalk` score overlap, 2048 Y-centering, Food `"End"` centering, Solitaire `max_height`). Visually verify all 7 platforms.
7. **PR 7: Touch Support (`PBL_TOUCH` on `emery` & `gabbro`)**
   - Enable `app_touch_navigation_enable(true)` on menus/instructions; add tap-to-move in Chess, swipe controls in 2048, tap-to-select in Solitaire/Decrypt/Blackjack, and touch drag/tap in Tennis/Food.

### P2 — Product Polish, Audio/Haptics & Architecture
8. **PR 8: Speaker SFX (`PBL_SPEAKER`), Haptics & RGB Backlight (`PBL_RGB_BACKLIGHT`)**
   - Add a lightweight `feedback.c/h` module with Sound/Vibes toggles in Settings, chiptune SFX on `flint`/`emery`, subtle RGB backlight cues on `emery`, and `UnobstructedArea` auto-pause for Food/Tennis.
9. **PR 9: Gameplay & Persistence Upgrades**
   - 2048 score/high-score/game-over + Undo; Chess async `"Thinking..."` timer + alpha-beta pruning + last-move highlight; Food high score; Solitaire empty-pile fix + Draw-1/Draw-3; Decrypt persistence.
10. **PR 10: Code Modularisation & Store Release Prep**
    - Deduplicate `draw_card()`/`shuffle()` into `cards.c`, optionally move `src/` → `src/c/`, generate fresh multi-platform screenshots & animated GIFs, and prepare for `pebble publish`.
