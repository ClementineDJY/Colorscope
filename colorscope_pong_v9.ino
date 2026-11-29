/*
DF Pong - Colorscope Controller (v8, direction mode)

Orange held in front of the sensor -> the paddle keeps moving up
Green held in front of the sensor -> the paddle keeps moving down
No colour / colour unclear -> the paddle stops

Compared with earlier versions:
1. Uses the game's "direction mode": sendControl(UP / DOWN / NEUTRAL).
   According to DF Pong, as long as you keep sending UP, the paddle keeps
   moving up, and sending NEUTRAL stops it.
   It no longer calculates the paddle position itself, so the paddle
   cannot get stuck at 0 / -90.
2. It only recognises the orange and green you recorded. Without a
   recording the paddle does not move (Serial Monitor shows NOT CALIBRATED).
3. The recorded colours are saved in the board's flash memory, so you do
   not need to record them again after power-off and restart.
   Only record them again if the lighting changes, or the colour tubes change.

How to record (the SW38 button on the Feather, not RESET):
  1) Twist ORANGE in front of the sensor, short-press SW38
     -> Serial Monitor: ORANGE saved
  2) Twist GREEN in front of the sensor, short-press SW38
     -> Serial Monitor: GREEN saved + READY
  3) Short-pressing again later = record again (starting from orange)
  Hold SW38 for about 2 seconds = turn the "sweep test" on/off
  (the paddle moves up and down by itself, to check the game connection)

When recording, put the colour tube where you normally hold it while
playing (do not hold it closer than usual), so the recorded values
match the values while playing.

Needs: DFPongController 2.4+, NimBLE-Arduino 2.x, Adafruit APDS9999.
Not compiled locally, please compile it in the Arduino IDE first.
*/

#include <DFPongController.h>
#include <Adafruit_APDS9999.h>
#include <Preferences.h>
#include <math.h>

DFPongController controller;
Adafruit_APDS9999 apds;
Preferences prefs;

// ---------- Settings ----------
int controllerNumber = 8;

const int nearValue = 400;          // Proximity above this = a colour tube is in front of the sensor
const int STABLE_LOOPS = 3;         // Switch only after 3 matching readings in a row (about 30 ms), to stop flicker
const float ACCEPT_FRACTION = 0.45; // How close to a recorded value counts (as a fraction of the orange-green separation): smaller is stricter

// ---------- Sensor data ----------
uint16_t proximityValue = 0;
uint32_t redValue, greenValue, blueValue, infraredValue;
float rg = 0;   // Red / green
float bg = 0;   // Blue / green

// ---------- Recorded colours ----------
float orangeRG = 0, orangeBG = 0;
float greenRG = 0, greenBG = 0;
bool orangeSet = false;
bool greenSet = false;
float separation = 0;

// ---------- Recognition / output ----------
int activeColour = 0;       // 1 = orange (up), -1 = green (down), 0 = none
int candidate = 0;
int candidateCount = 0;
const char* whyHold = "";
int lastCommand = NEUTRAL;

const char* paddleColors[] = {
  "#30b532",  // 0: your starting green
  "#ff7a1a",  // 1: Colorscope orange
  "#41fb44",  // 2: your earlier bright green
  "#ffd60a",  // 3: yellow
  "#00c2ff",  // 4: cyan
  "#ff5da2"   // 5: pink
};
const int paddleColorCount = 6;
int paddleColorIndex = 0;  // 0 = "#30b532", the colour set in setup()
unsigned long lastColorChangeAt = 0;

// ---------- Button ----------
int buttonPin = BUTTON;
int lastButtonState = HIGH;
unsigned long pressStart = 0;

// ---------- Test ----------
bool testSweep = false;
unsigned long sweepStart = 0;
unsigned long lastPrint = 0;

// Read the sensor
void readSensor()
{
  apds.readProximity(&proximityValue);
  apds.getRGBIRData(&redValue, &greenValue, &blueValue, &infraredValue);

  if (greenValue > 0)
  {
    rg = (float)redValue / (float)greenValue;
    bg = (float)blueValue / (float)greenValue;
  }
}

float ratioDistance(float r1, float b1, float r2, float b2)
{
  return sqrt((r1 - r2) * (r1 - r2) + (b1 - b2) * (b1 - b2));
}


// Save / load the recorded colours (flash)

void saveCalibration()
{
  prefs.begin("colorscope", false);
  prefs.putFloat("oRG", orangeRG);
  prefs.putFloat("oBG", orangeBG);
  prefs.putFloat("gRG", greenRG);
  prefs.putFloat("gBG", greenBG);
  prefs.putBool("set", true);
  prefs.end();
}

void loadCalibration()
{
  prefs.begin("colorscope", true);
  bool saved = prefs.getBool("set", false);
  if (saved)
  {
    orangeRG = prefs.getFloat("oRG", 0);
    orangeBG = prefs.getFloat("oBG", 0);
    greenRG = prefs.getFloat("gRG", 0);
    greenBG = prefs.getFloat("gBG", 0);
    orangeSet = true;
    greenSet = true;
    separation = ratioDistance(orangeRG, orangeBG, greenRG, greenBG);
  }
  prefs.end();
}


// Record: take a 0.2 second average

bool captureColour(float &outRG, float &outBG)
{
  float sumRG = 0;
  float sumBG = 0;
  int n = 0;

  for (int i = 0; i < 20; i++)
  {
    controller.update();
    readSensor();
    if (proximityValue >= nearValue)
    {
      sumRG += rg;
      sumBG += bg;
      n++;
    }
    delay(10);
  }

  if (n < 15)
  {
    Serial.print("Colour too far / not aligned (prox ");
    Serial.print(proximityValue);
    Serial.print(" < ");
    Serial.print(nearValue);
    Serial.println("). Twist the colour in front of the sensor and press again.");
    return false;
  }

  outRG = sumRG / n;
  outBG = sumBG / n;
  return true;
}

void calibrate()
{
  if (orangeSet && greenSet)
  {
    orangeSet = false;
    greenSet = false;
    activeColour = 0;
    Serial.println("Recalibrating: orange first.");
  }

  if (!orangeSet)
  {
    if (captureColour(orangeRG, orangeBG))
    {
      orangeSet = true;
      Serial.print("ORANGE saved  R/G: ");
      Serial.print(orangeRG, 3);
      Serial.print("  B/G: ");
      Serial.println(orangeBG, 3);
      Serial.println("Now twist GREEN in front of the sensor and short-press SW38.");
    }
  }
  else if (!greenSet)
  {
    if (captureColour(greenRG, greenBG))
    {
      greenSet = true;
      separation = ratioDistance(orangeRG, orangeBG, greenRG, greenBG);

      Serial.print("GREEN saved   R/G: ");
      Serial.print(greenRG, 3);
      Serial.print("  B/G: ");
      Serial.println(greenBG, 3);
      Serial.print("Orange-vs-green separation: ");
      Serial.println(separation, 3);

      if (separation < 0.10)
      {
        Serial.println("WARNING: orange and green are too similar. Press SW38 again to record both again.");
      }

      saveCalibration();
      Serial.println("Saved to flash. READY: orange = UP, green = DOWN");
    }
  }
}


// Decide which colour this is now (only the recorded ones)
int classifyColour()
{
  if (!orangeSet || !greenSet)
  {
    whyHold = "NOT CALIBRATED: short-press SW38 on orange, then on green";
    return 0;
  }

  if (proximityValue < nearValue)
  {
    whyHold = "no tube in front of sensor (prox < nearValue)";
    return 0;
  }

  float dO = ratioDistance(rg, bg, orangeRG, orangeBG);
  float dG = ratioDistance(rg, bg, greenRG, greenBG);
  float tolerance = separation * ACCEPT_FRACTION;

  if (dO < dG && dO < tolerance) return 1;
  if (dG < dO && dG < tolerance) return -1;

  whyHold = "colour is neither the recorded orange nor the recorded green";
  return 0;
}

void updateColour()
{
  int now = classifyColour();

  if (now == candidate)
  {
    if (candidateCount < 1000) candidateCount++;
  }
  else
  {
    candidate = now;
    candidateCount = 1;
  }

  if (candidateCount >= STABLE_LOOPS)
  {
    activeColour = candidate;
  }
}


void gameEvent(int event, int value)
{
  // Only paddle hitting the puck changes the colour.
  // Wall bounces and the other player's hits are not EVENT_HIT.
  if (event != EVENT_HIT) return;

  // The config can only update every 250 ms (DFPONG API 1.3).
  if (millis() - lastColorChangeAt < 250) return;
  lastColorChangeAt = millis();

  // Move to the next colour, back to 0 after the last one.
  paddleColorIndex = (paddleColorIndex + 1) % paddleColorCount;
  controller.setPlayerColor(paddleColors[paddleColorIndex]);
}

// SETUP
void setup()
{
  Serial.begin(9600);
  pinMode(buttonPin, INPUT_PULLUP);

  // STEMMA QT power
  pinMode(NEOPIXEL_I2C_POWER, OUTPUT);
  digitalWrite(NEOPIXEL_I2C_POWER, HIGH);
  delay(50);

  if (!apds.begin())
  {
    Serial.println("No APDS-9999 found! Check the STEMMA QT cable");
  }

  apds.enableProximitySensor(true);
  apds.setProxResolution(APDS9999_PROX_RES_11BIT);
  apds.setLEDPulses(32);
  apds.setLEDCurrent(APDS9999_LED_CURRENT_25MA);
  apds.enableLightSensor(true);
  apds.setRGBMode(true);

  loadCalibration();

  controller.setControllerNumber(controllerNumber);
  controller.setStatusLED(LED_BUILTIN);

  controller.setPlayerColor("#41fb44");
  controller.setMoveSpeed(8);
  controller.setPaddleSize(111);
  controller.setHitSound("ding");
  controller.setScoreSound("pluck");
  controller.setWinSound("gong");

  controller.onGameEvent(gameEvent);
  controller.begin();

  Serial.println("======================");
  Serial.println("COLORSCOPE PONG v8 (direction mode)");
  Serial.println("======================");
  if (orangeSet && greenSet)
  {
    Serial.print("Loaded saved colours. Orange R/G ");
    Serial.print(orangeRG, 2);
    Serial.print(", green R/G ");
    Serial.println(greenRG, 2);
  }
  else
  {
    Serial.println("No saved colours yet.");
    Serial.println("1. Twist ORANGE in front of the sensor, SHORT-press SW38.");
    Serial.println("2. Twist GREEN in front of the sensor, SHORT-press SW38.");
  }
  Serial.println("Hold SW38 for 2 s = sweep test on/off.");
}


// Main loop

void loop()
{
  controller.update();   // Needed every loop

  readSensor();

  // Button: short press = record, long press of 2 seconds = sweep test (decided on release)
  int buttonState = digitalRead(buttonPin);
  if (buttonState == LOW && lastButtonState == HIGH)
  {
    pressStart = millis();
  }
  if (buttonState == HIGH && lastButtonState == LOW)
  {
    unsigned long held = millis() - pressStart;
    if (held >= 2000)
    {
      testSweep = !testSweep;
      sweepStart = millis();
      Serial.println(testSweep ? "SWEEP TEST ON: paddle moves by itself" : "SWEEP TEST OFF");
    }
    else if (held > 30)
    {
      calibrate();
    }
  }
  lastButtonState = buttonState;

  int command = NEUTRAL;

  if (testSweep)
  {
    // 2 seconds up, 2 seconds down
    command = (((millis() - sweepStart) / 2000) % 2 == 0) ? UP : DOWN;
  }
  else
  {
    updateColour();

    if (activeColour == 1)       command = UP;     // Orange: keep moving up
    else if (activeColour == -1) command = DOWN;   // Green: keep moving down
    else                         command = NEUTRAL;
  }

  controller.sendControl(command);
  lastCommand = command;

  if (millis() - lastPrint >= 200)
  {
    lastPrint = millis();

    Serial.print("Prox: ");
    Serial.print(proximityValue);
    Serial.print(" | R/G: ");
    Serial.print(rg, 2);
    Serial.print(" B/G: ");
    Serial.print(bg, 2);
    Serial.print(" | sending: ");
    if (command == UP)        Serial.print("UP     ");
    else if (command == DOWN) Serial.print("DOWN   ");
    else                      Serial.print("NEUTRAL");

    if (!testSweep && command == NEUTRAL)
    {
      Serial.print(" | ");
      Serial.print(whyHold);
    }
    Serial.println();
  }

  delay(10);
}
