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

File: `dfponggame_trial2_belt.ino`

| Function | What it does |
| --- | --- |
| `setup()` | Initialises Serial, the button, STEMMA QT power, the APDS9999 (proximity + RGB), and the DF Pong controller; prints the calibration prompts |
| `readColor()` | Reads proximity and RGBIR data, and normalises RGB to 0–255 using the strongest channel |
| `calibrateColor()` | Calibrates the current colour when the button is pressed: the first press stores orange, the second stores green; if it is too far (`proximity < 100`) it refuses and shows a message |
| `colorDistance()` | Calculates the Euclidean distance between the current RGB and a calibrated RGB |
| `colorControl()` | The core check: returns immediately if both colours are not calibrated yet, or if the colour is too far; otherwise only the colour that is in range and closer moves the paddle |
| `loop()` | `controller.update()` → `readColor()` → button check → `colorControl()` → `constrain()` to limit the range → one `sendPosition()` → print status every 200 ms |

### Run logic

```text
Power on
  → Not calibrated: wait for calibration, paddle does not move
  → Twist orange to the sensor, press the button: orange is stored
  → Twist green to the sensor, press the button: green is stored, READY
  → Normal running:
      Orange aligned → up (continuous mode: -3 degrees per round / jump mode: straight to -90)
      Green aligned → down (continuous mode: +3 degrees per round / jump mode: straight to +90)
      Neither aligned / cannot tell them apart → hold the current position
```

### Mutual-exclusion rule (in code)

The paddle only moves when both of these are true at the same time:

1. That colour's distance is `< COLOR_RANGE` (55)
2. That colour's distance is `<` the other colour's distance

In every other case — both far away, both close, neither in range, or proximity too low — the paddle does not move. So even if the cardboard does not block the light completely and both colours leak into the sensor, the paddle will not jump around.

## 7. Calibration procedure

1. Upload the code and open the Serial Monitor at 9600 baud.
2. Twist orange in front of the sensor and press the Feather button until you see `ORANGE CALIBRATED!`.
3. Twist green in front of the sensor and press the button until you see `GREEN CALIBRATED!` / `BELT CONTROL READY!`.
4. Twist orange and green in turn, and check that the Serial Monitor prints `ORANGE - UP` / `GREEN - DOWN` and that the paddle position follows.
5. With neither colour aligned, confirm that the paddle stays where it is.

Note: the colour must be close enough during calibration, `proximity >= 100`. If it is too far, the code prints `Colour too far!` and does not save it.

## 8. To confirm / to test

These could not be fixed while writing the plan; fill them in after testing on the real hardware:

- [ ] **Movement mode**: the default is continuous movement (`JUMP_TO_END = false`). If it feels too slow / too hard to stop in play, change it to `true` to jump to the top / bottom, or adjust `MOVE_STEP`.
- [ ] **Sensor placement**: the plan assumes a single APDS9999 fixed in place, facing the two tubes. If there is actually one sensor per tube, or the sensor moves with a tube, the `readColor()` / calibration logic will need to change.
- [ ] **Proximity threshold**: twisting may change the distance from the sensor to the colour, so `nearValue = 100` needs to be re-measured on the real hardware with the Serial Monitor. Too sensitive and it will trigger by mistake; too insensitive and it will not recognise the colour.
- [ ] **Light**: the tubes on the belt are semi-open, so changes in ambient light may affect the RGB readings. If it is unstable outdoors / in strong light, calibrate indoors first, or tighten `COLOR_RANGE`.
- [ ] **Compile check**: the trial2 draft had **not been compiled in the Arduino IDE** when this plan was written. It must compile in the Arduino IDE (DFPongController 2.4+) before uploading.

## 9. Test steps

1. Compile `dfponggame_trial2_belt.ino` in the Arduino IDE, then upload it to the Feather ESP32 V2 once it compiles.
2. Calibrate orange and green as in Section 7.
3. Open the DF Pong test link `?test=1` and connect controller 8.
4. Twist orange: the paddle should move up; twist green: it should move down; move neither into place: the paddle should stop.
5. Twist back and forth quickly, and confirm that both directions are never triggered at the same time and the paddle does not jump around.
6. Record the results: whether `MOVE_STEP` feels right, and whether `nearValue` / `COLOR_RANGE` need adjusting.

## 10. File list

- `dfponggame_trial1_fixed.ino` — fixed trial1, orange up / blue down, jump mode
- `dfponggame_trial2_belt.ino` — draft for this plan, orange up / green down, continuous movement by default; Settings Builder custom settings added: player colour `#41fb44`, moveSpeed 8, paddleSize 111, hit sound ding, score sound pluck, win sound gong
- `DF-Pong-Starter-Light.ino` / `DF-Pong-Starter-Buttons.ino` — DF Pong starter references, not used directly in this version
- `DF-Pong-GameEvents-05-OwnSounds.ino` — Game Events reference (buzzer pin 27), optional, to add later
- This file: `DF-Pong-Belt-Twist-Code-Plan-EN.md` — English version of the code plan record
- Chinese version: `DF-Pong-Belt-Twist-Code-Plan.md` — kept unchanged

## 11. Next steps

1. Confirm the movement mode (continuous vs. jump) and how the sensor is mounted.
2. Compile and upload trial2 in the Arduino IDE, then run the calibration and tests in Sections 7 and 9.
3. Adjust `MOVE_STEP` / `nearValue` / `COLOR_RANGE` from the test results, and write the final values back into Sections 5 and 8 of this file.
