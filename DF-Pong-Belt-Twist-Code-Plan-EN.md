# DF Pong — Belt Twist Controller Code Plan-1

- Date: 2026-11-17, rewritten 2026-11-28 to describe v8 and v9
- Status: Draft, to be confirmed by testing
- Source: https://github.com/ClementineDJY/Colorscope
- Corresponding code: colorscope_pong_v8.ino (410 lines) and colorscope_pong_v9.ino (422 lines) from that repository
- Test game: https://digitalfuturesocadu.github.io/df-pong/game/cc26/?test=1
- controllerNumber: 8 (Clementine Jiayi Dong's own number; the 1 in the starters is only a placeholder)

This version replaces the trial2-based plan. The trial2 draft (dfponggame_trial2_belt.ino, position mode with sendPosition(), paddlePosition, topAngle / bottomAngle, COLOR_RANGE 55, nearValue 100, MOVE_STEP 3, JUMP_TO_END) is no longer described here; the file is kept in the folder for reference only.

## Summary in one sentence

The DF Pong controller hangs from a belt, with two twistable tubes that bring only one colour in front of the sensor at a time: orange = paddle up, green = paddle down, the two colours are never recognised together, and the paddle stops when neither is aligned.

The two colours are never recognised together, and the paddle stops when neither is aligned — in direction mode, using sendControl(UP / DOWN / NEUTRAL).

## 1. Core idea

### Physical structure

- The controller hangs from a belt, so it does not need to be held in the hands the whole time.
- There is one tube on each side, with fabric around the opening, and each tube can twist independently.
- Left tube: orange triangle; right tube: green square. Colour plus shape gives a double cue, so they can still be told apart by touch or at a glance while wearing it.
- A piece of cardboard separates the two tubes. It blocks light and stops both colours from entering the sensor's view at the same time.
- The sensor sees only one colour, with at most one colour valid at any moment.

### Control mapping

| Colour aligned with the sensor | Shape | Paddle action |
| --- | --- | --- |
| Orange | Triangle | Up — `sendControl(UP)`, sent every loop while aligned |
| Green | Square | Down — `sendControl(DOWN)`, sent every loop while aligned |
| Neither aligned | — | Stop — `sendControl(NEUTRAL)` |
| Both look alike / neither looks alike | — | Stop — `sendControl(NEUTRAL)` |

## 2. Hardware

- Board: Feather ESP32 V2
- Colour / distance sensor: Adafruit APDS9999, I2C wiring SDA 22 / SCL 20, 3V + GND, or via STEMMA QT
- Libraries: DFPongController 2.4+ (2.5+ for the v9 hit-colour event), NimBLE-Arduino 2.x, `Preferences` (built in, for flash storage)
- Other hardware already installed (not used directly by this version of the code, but part of the same setup): Adafruit LSM6DS IMU, Madgwick angle estimation
- Calibration button: the Feather's SW38 button, `BUTTON`, `INPUT_PULLUP`, pressed = LOW. This is not the reset button.

## 3. Software basis

This plan describes v8 and v9 from the Colorscope repository, not trial1 / trial2.

- v8 is the working direction-mode version. Jiayi reported v8 **works**.
- v9 in the repository is v8 plus the hit-colour cycle only (see Section 4). Its header and Serial banner still say v8 — see Section 8.
- v8/v9 do not calculate a paddle position. There is no `paddlePosition`, `topAngle`, `bottomAngle`, 

## 4. Key changes from trial1

| Item | trial1 | trial2 (this plan) |
| --- | --- | --- |
| Down colour | Blue card | **Green** |
| Up colour | Orange card | Orange (unchanged) |
| Calibration order | Orange first, then blue | **Orange first, then green** |
| Mutual-exclusion check | Present (the closer colour wins) | Kept and made explicit: a colour only moves the paddle when it is inside `COLOR_RANGE` **and** clearly closer than the other one, otherwise nothing moves |
| Movement mode | Jump straight to the top / bottom when a colour is seen | **A switch `JUMP_TO_END` is added**; continuous movement by default, set it to `true` to return to trial1-style jumping |
| Physical form | Hand-held cards held close to the sensor | **Belt-mounted twistable double tubes**, only one colour aligned at a time |


v8 vs. v9

| Item | v8 | v9 (GitHub) |
| --- | --- | --- |
| Movement | Direction mode: `sendControl(UP / DOWN / NEUTRAL)` | Same as v8 |
| Colour recognition | R/G and B/G ratios vs. recorded colours, `STABLE_LOOPS 3` | Same as v8 |
| Calibration storage | `Preferences`, namespace `"colorscope"` | Same as v8 |
| Sweep test | Long-press SW38 ~2 s toggles it | Same as v8 |
| Hit-colour cycle | No | **Yes: `gameEvent()` on `EVENT_HIT`** (see below) |
| Settings in `setup()` | `#41fb44`, moveSpeed 8, paddleSize 111, ding / pluck / gong | Same as v8: `#41fb44`, moveSpeed 8, paddleSize 111, ding / pluck / gong |
| Header / Serial banner | v8, `COLORSCOPE PONG v8 (direction mode)` | Still v8, `COLORSCOPE PONG v8 (direction mode)` — not updated |

v9 hit-colour cycle (v9 only)

- `paddleColors[]` (6 colours): `#30b532`, `#ff7a1a`, `#41fb44`, `#ffd60a`, `#00c2ff`, `#ff5da2`.
- `gameEvent(int event, int value)` runs on every game event. It returns unless the event is `EVENT_HIT`, so wall bounces and the other player's hits do not change the colour.
- A 250 ms guard (`lastColorChangeAt`) skips hits sooner than 250 ms after the last change, because the DFPONG API 1.3 config can only update every 250 ms.
- On a hit it moves to the next colour in the list, wrapping back to 0, and calls `controller.setPlayerColor()`.
- `controller.onGameEvent(gameEvent);` is registered in `setup()` before `controller.begin()`.
- Needs the 2026 game and DFPongController 2.5+. `EVENT_HIT` is experimental in DFPONG API 1.3.
- Known mismatch in the GitHub v9 file: `paddleColors[0]` is `#30b532`, described in the code as "your starting green" / "the colour set in setup()", but `setup()` still sets `#41fb44`. The first hit therefore goes to index 1 (`#ff7a1a`), and `#30b532` is only reached when the cycle wraps around. The local `colorscope_pong_v9_hit_color.ino` changes `setup()` to `#30b532` (with moveSpeed 11, paddleSize 137, and `setControllerName("Clementine")`); the GitHub v9 file does not.

## 5. Key parameters

| Parameter | Value | Notes |
| --- | --- | --- |
| `controllerNumber` | `8` | Jiayi's number |
| `nearValue` | `400` | Proximity threshold; below it the colour is treated as too far and nothing counts. See Section 8 — this value is known to be too high in some play positions. |
| `STABLE_LOOPS` | `3` | A colour must classify the same way 3 readings in a row (~30 ms) before it counts, to stop flicker |
| `ACCEPT_FRACTION` | `0.45` | Tolerance = orange–green separation × 0.45. Smaller is stricter. |
| `separation` | computed | Distance between the recorded orange and green in R/G–B/G space, computed after green is recorded and again on load from flash |
| `controller.setPlayerColor("#41fb44")` | `#41fb44` | Player colour, bright green, in both v8 and v9 `setup()` |
| `controller.setMoveSpeed(8)` | `8` | Move speed in the DF Pong library |
| `controller.setPaddleSize(111)` | `111` | Paddle height is 111% of normal |
| `controller.setHitSound("ding")` | `ding` | Hit sound |
| `controller.setScoreSound("pluck")` | `pluck` | Score sound |
| `controller.setWinSound("gong")` | `gong` | Win sound |
| Serial baud rate | `9600` | Serial Monitor for calibration and debugging |
| `loop()` delay | `10 ms` | Read the sensor and send one control command per round |
| Serial print interval | `200 ms` | Print proximity / R/G / B/G / sending state |
| `captureColour()` | 20 readings, 200 ms | Averages R/G and B/G over 20 readings (10 ms apart); at least 15 must be in range (`proximity >= nearValue`), otherwise recording fails |

## 6. Code structure

Files: `colorscope_pong_v8.ino`, `colorscope_pong_v9.ino`

| Function | What it does |
| --- | --- |
| `readSensor()` | Reads proximity and RGBIR data, and computes the ratios `rg = red / green` and `bg = blue / green` |
| `ratioDistance()` | Distance between two colours in R/G–B/G space |
| `saveCalibration()` | Saves the recorded orange/green R/G and B/G to flash (`Preferences`, namespace `"colorscope"`, keys `oRG` / `oBG` / `gRG` / `gBG` / `set`) |
| `loadCalibration()` | Loads the saved colours from flash at startup, if present, and recomputes `separation` |
| `captureColour()` | Takes a 0.2-second average (20 readings); returns false if fewer than 15 readings are in range |
| `calibrate()` | Records orange first, then green. If both are already set, a new short-press starts again from orange. After green is saved it prints the separation, warns if it is < 0.10, and saves to flash. |
| `classifyColour()` | Returns 1 = orange, -1 = green, 0 = none. Returns 0 if not calibrated, if `proximity < nearValue`, or if neither recorded colour is within tolerance and closer than the other. Sets `whyHold` when it returns 0. |
| `updateColour()` | Runs `classifyColour()` every loop and only changes `activeColour` after `STABLE_LOOPS` matching readings in a row |
| `gameEvent()` (v9 only) | On `EVENT_HIT`, and at most every 250 ms, moves to the next colour in `paddleColors[]` and calls `setPlayerColor()` |
| `setup()` | Initialises Serial, the button, STEMMA QT power, the APDS9999 (proximity + RGB), loads the saved calibration, sets the controller number and Settings Builder values, registers `onGameEvent` (v9 only), and calls `controller.begin()` |
| `loop()` | `controller.update()` → `readSensor()` → button handling (short-press = record, long-press ≥ 2 s = sweep test on/off) → sweep test or `updateColour()` → `sendControl(command)` → print status every 200 ms |

### Run logic

```text
Power on
  → Load saved colours from flash, if any:
      "Loaded saved colours. Orange R/G …, green R/G …"
    If none: "No saved colours yet."
  → Short-press SW38 on orange: ORANGE saved (R/G, B/G printed)
  → Short-press SW38 on green: GREEN saved + separation printed,
      saved to flash, READY: orange = UP, green = DOWN
  → Normal running, every loop:
      Orange classified 3 times in a row → sendControl(UP)
      Green classified 3 times in a row → sendControl(DOWN)
      Neither / unclear → sendControl(NEUTRAL)
  → Long-press SW38 ~2 s: sweep test on/off —
      paddle moves up 2 s, down 2 s, by itself, to check the game connection
  → v9 only: on EVENT_HIT, paddle colour cycles to the next colour in paddleColors[]
```

### Classification rule (in code)

A colour only counts when all of these are true:

1. Both colours have been recorded (or loaded from flash).
2. `proximity >= nearValue` (400).
3. Its ratio distance to a recorded colour is smaller than the other colour's distance, and smaller than `tolerance = separation × ACCEPT_FRACTION` (0.45).

Anything else returns 0 (NEUTRAL). Colour is judged by R/G and B/G ratios, not by absolute RGB distance — green is only 42 away from no-colour in normalised RGB, so absolute RGB distance cannot separate green.

## 7. Calibration procedure

1. Upload the code and open the Serial Monitor at 9600 baud.
2. Check the startup line: if colours were saved before, it prints `Loaded saved colours. Orange R/G …, green R/G …`. No re-recording is needed after power-off and restart, unless the lighting or the colour tubes changed.
3. To record (or re-record): twist orange in front of the sensor at the distance you normally play at — do not hold it closer than usual — and short-press SW38. You should see `ORANGE saved R/G: … B/G: …`.
4. Twist green in front of the sensor and short-press SW38. You should see `GREEN saved …`, the orange-vs-green separation, and `Saved to flash. READY: orange = UP, green = DOWN`.
5. If the separation is < 0.10, the code warns that orange and green are too similar; press SW38 again to record both again.
6. Short-pressing SW38 again later starts a new recording from orange.
7. If recording fails, the code prints `Colour too far / not aligned (prox … < 400)`. Twist the colour in front of the sensor and press again.

Note: uploading new code does not clear the flash-saved colours (`Preferences`, `"colorscope"`). A wrong calibration persists across restarts until you re-record.

## 8. Known issues — read before testing v9

These come from the v9 Serial log diagnosis on 2026-11-18, and from reading the GitHub v9 file:

- [ ] **`nearValue` 400 is too high.** Orange at Prox 125–361 with R/G 0.80–0.86 was rejected as NEUTRAL (`prox < nearValue`); only Prox ≥ 612 triggered UP. v7 used `nearValue` 150, and v10 changed it to 150. Re-check 400 at playing distance, and record the colours at playing distance.
- [ ] **Flash calibration can be wrong and persists.** Green-like readings (Prox 2047, R/G 0.44–0.55, B/G 0.40–0.45) sent UP, while DOWN only fired at R/G 1.16–1.83, B/G 0.17–0.28, so the saved green in flash was near ~1.4, not the expected (0.42, 0.33), and the saved orange was near baseline ~0.60–0.70. Check the startup `Loaded saved colours` line after reset, and re-record both colours in order, orange first then green, if it looks wrong.
- [ ] **`whyHold` print bug.** `whyHold` is only updated when `classifyColour()` returns 0, so some log lines show a stale reason, for example `Prox 2047 NEUTRAL | prox<nearValue` and `Prox 169 UP`. They are stale-transition snapshots (`STABLE_LOOPS` 3 + 200 ms print vs. 10 ms loop), not the true current decision.
- [ ] **v9 header / banner still say v8.** The GitHub v9 file header says `(v8, direction mode)` and `setup()` prints `COLORSCOPE PONG v8 (direction mode)`. Uploading v9 therefore looks like v8 in the Serial Monitor. Update the header and banner to v9 if this file is kept.
- [ ] **v9 starting-colour mismatch.** See Section 4: `paddleColors[0]` is `#30b532`, but `setup()` sets `#41fb44`. The first hit goes to `#ff7a1a`, not `#30b532`.
- [ ] **Sensor placement:** the plan assumes a single APDS9999 fixed in place, facing the two tubes. If there is actually one sensor per tube, or the sensor moves with a tube, the `readSensor()` / calibration logic will need to change.
- [ ] **Light:** the tubes on the belt are semi-open, so changes in ambient light may affect the RGB readings. If it is unstable outdoors / in strong light, calibrate indoors first.
- [ ] **Compile check:** the GitHub files say "Not compiled locally, please compile it in the Arduino IDE first." Compile in the Arduino IDE (DFPongController 2.4+, 2.5+ for v9) before uploading.

## 9. Test steps

1. Compile `colorscope_pong_v8.ino` in the Arduino IDE, then upload it to the Feather ESP32 V2 once it compiles. v8 is the version Jiayi reported works.
2. Check the startup line for `Loaded saved colours`, or record orange then green as in Section 7.
3. Open the DF Pong test link `?test=1` and connect controller 8.
4. Twist orange: the paddle should keep moving up while aligned; twist green: it should keep moving down; move neither into place: it should stop.
5. Long-press SW38 ~2 s to check the sweep test: the paddle should move up 2 s, down 2 s, by itself.
6. Compile and upload `colorscope_pong_v9.ino` and repeat steps 3–4, then check the hit-colour cycle: each hit on your paddle should change its colour to the next one in `paddleColors[]`.
7. Twist back and forth quickly, and confirm that both directions are never triggered at the same time and the paddle does not jump around.
8. Record the results: whether `nearValue` 400 is usable at playing distance, whether the saved flash colours match the expected orange R/G ~0.84 and green R/G ~0.42, and whether the v9 header / starting-colour issues above need fixing.

## 10. File list

- `colorscope_pong_v8.ino` — v8, direction mode, `sendControl`, flash-saved colours, sweep test. Settings: `#41fb44`, moveSpeed 8, paddleSize 111, hit ding, score pluck, win gong.
- `colorscope_pong_v9.ino` — v9, v8 plus the hit-colour cycle (`gameEvent()`, `paddleColors[]`, `onGameEvent`). Settings in `setup()` are the same as v8. Header / banner still say v8.
- `colorscope_pong_v9_hit_color.ino` (local only, not in the GitHub repo) — the hit-colour version with the new settings: `setControllerName("Clementine")`, `#30b532`, moveSpeed 11, paddleSize 137, pointsToWin 11, speedIncrement 0.05.
- `colorscope_pong_v11.ino` (local only, not in the GitHub repo) — complete version with the v11 settings: `#30b532`, moveSpeed 12, paddleSize 151, pointsToWin 11, puckSpeed 5, speedIncrement 0.02.
- `dfponggame_trial1_fixed.ino` / `dfponggame_trial2_belt.ino` — trial1 / trial2, superseded by v8/v9 for this plan; kept in the folder for reference.
- `DF-Pong-Starter-Light.ino` / `DF-Pong-Starter-Buttons.ino` — DF Pong starter references, not used directly in this version.
- `DF-Pong-GameEvents-05-OwnSounds.ino` — Game Events reference (buzzer pin 27), optional, to add later.
- This file: `DF-Pong-Belt-Twist-Code-Plan-EN.md` — English version of the code plan record, now describing v8 and v9 from https://github.com/ClementineDJY/Colorscope
- Chinese version: `DF-Pong-Belt-Twist-Code-Plan.md` — still describes trial2; update it separately if it should also describe v8 and v9.


## 11. Next steps

1. Test v8 first (it works), then v9, using the steps in Section 9.
2. Decide `nearValue`: 400 as in v8/v9, or 150 as in v7/v10, based on the proximity readings at playing distance.
3. Fix the v9 header / banner to say v9, and decide the v9 starting colour: `#41fb44` as in `setup()`, or `#30b532` as in `paddleColors[0]`.
4. Write the final `nearValue`, tolerance, and starting-colour values back into Sections 5 and 8 of this file.
