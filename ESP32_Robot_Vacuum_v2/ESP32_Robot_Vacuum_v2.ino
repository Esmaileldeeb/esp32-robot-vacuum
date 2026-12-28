/*
 ===============================================================================
  ESP32 AUTONOMOUS ROBOT VACUUM  —  Firmware v2.4 (merged + Wi-Fi console)
 ===============================================================================
  Merges the original time-based ZIGZAG firmware with the v1.0 reactive
  firmware, on the ORIGINAL zigzag wiring (no rewiring needed).

  Board    : ESP32 DevKit V1, 38-pin (CP2102)   -> Arduino board "ESP32 Dev Module"
  Core     : Arduino-ESP32 2.x or 3.x (PWM API picked automatically)
  Libraries: none (Preferences is part of the core)
  Serial   : 115200 baud, line ending "Newline". Type  h  for commands.
  Wi-Fi    : the robot is a hotspot "RobotVacuum" (password vacuum123).
             Open http://192.168.4.1 for the live console (dashboard_html.h).
             The web server runs on core 0; safety and navigation on core 1,
             so a slow phone can never delay the lift or fire stop.

  Hardware : L298N (ENA/ENB jumpers ON, speed = PWM on IN1..IN4), 2x TT motors
             4x HC-SR04 (front / left / right / rear), ECHO via 1k/2k divider
             2x downward IR (lift), 2x flame modules (digital DO), LDR (analog)
             vacuum fan on a logic-level MOSFET, on-board LED for status
  Encoders : none -> moves and turns are TIME-CALIBRATED (serial commands)

  v2.4: 35 ms between pings (no echo crosstalk), "very close" needs 2 readings in a row,
        bounce stop and decision use the same filtered distance (no stop/clear loop).
  v2.3: lift = BOTH IR off the floor for 150 ms (one flickering IR no longer stops the robot).
  v2.2: default mode is BOUNCE = reactive free-space navigation
        (any of front/left/right within the safety distance -> stop -> analyze
        -> turn toward the most free space -> move 3 cm -> continue).
        Boot prints the reset reason (catches brownouts), Wi-Fi start-up result,
        and the  t  command / console button tests each wheel on its own.

  Two navigation modes (switch with  m , default BOUNCE):
    ZIGZAG  boustrophedon lanes: pass -> 90 -> lane shift -> 90 -> next pass.
            Room edge -> 180 and sweep back. Repeatedly blocked -> free-space
            escape turn, then zigzag continues.
    BOUNCE  obstacle -> stop -> turn toward the largest free space (90 or 180),
            never back into a recently blocked heading -> move 3 cm -> go on.

  Priority (checked every loop, nothing blocks):
    1. LIFT   (IR)    -> motors + fan off, auto-resume once back on the floor
    2. FIRE   (flame) -> motors + fan off, reported; latched by default
    3. BOOT delay, PAUSE, FRONT-SENSOR FAULT
    4. Navigation
  Every motor command also passes through motorsAllowed(): a lifted robot or an
  active fire alarm can never drive the wheels, whatever navigation asks for.

  Fixes vs the original zigzag code (summary):
    - flame protection was disabled (FLAME_ENABLED = false)
    - GPIO36/39 glitch while the ADC reads the LDR shortened FRONT/REAR echoes
    - zigzag kept sweeping into the room edge after a 180 turn
    - IR floor level was hard-coded (now learned at boot, or fixed)
    - echo interrupt had no "armed" guard
    - lift now has priority over fire, as specified
 ===============================================================================
*/

#include <Arduino.h>
#include <Preferences.h>
#include "driver/gpio.h"
#include <WiFi.h>
#include "esp_system.h"
#include <WebServer.h>
#include "dashboard_html.h"

// ============================================================================
// 1) PIN MAP  — identical to the original zigzag wiring
// ============================================================================
// L298N, ENA/ENB jumpers stay ON -> speed is PWM on the IN pins
constexpr uint8_t PIN_IN1 = 25;   // left motor A
constexpr uint8_t PIN_IN2 = 26;   // left motor B
constexpr uint8_t PIN_IN3 = 27;   // right motor A
constexpr uint8_t PIN_IN4 = 14;   // right motor B (GPIO14 pulses for a few ms at boot)

// HC-SR04: TRIG = output, ECHO = input-only pin through a 1k/2k divider
constexpr uint8_t PIN_US_FRONT_TRIG = 4;
constexpr uint8_t PIN_US_FRONT_ECHO = 36;  // VP
constexpr uint8_t PIN_US_LEFT_TRIG  = 16;
constexpr uint8_t PIN_US_LEFT_ECHO  = 35;
constexpr uint8_t PIN_US_RIGHT_TRIG = 17;
constexpr uint8_t PIN_US_RIGHT_ECHO = 34;
constexpr uint8_t PIN_US_REAR_TRIG  = 23;
constexpr uint8_t PIN_US_REAR_ECHO  = 39;  // VN

constexpr uint8_t PIN_IR_LEFT   = 13;  // downward IR, digital DO
constexpr uint8_t PIN_IR_RIGHT  = 18;
constexpr uint8_t PIN_FLAME_1   = 19;  // flame module DO
constexpr uint8_t PIN_FLAME_2   = 32;
constexpr uint8_t PIN_LDR       = 33;  // ADC1
constexpr uint8_t PIN_FAN       = 21;  // MOSFET gate
constexpr uint8_t PIN_STATUS_LED = 2;  // on-board blue LED (was unused)

// ============================================================================
// 2) CONFIGURATION  — every distance, speed and timing lives here
// ============================================================================
// ---- Motors (PWM on IN pins, 0..255) ----
constexpr uint32_t PWM_FREQ_HZ         = 1000;
constexpr uint8_t  PWM_BITS            = 8;
constexpr uint8_t  CRUISE_PWM          = 145;   // zigzag cleaning speed
constexpr uint8_t  SLOW_PWM            = 125;   // when an obstacle is near
constexpr uint8_t  MANEUVER_PWM        = 130;   // 3 cm step, lane shift, backing up (calibrated)
constexpr uint8_t  TURN_PWM            = 145;   // pivot turns (calibrated)
constexpr uint8_t  MIN_PWM             = 90;    // default per-wheel minimum (calibrate: minl / minr)
constexpr bool     RAMP_ENABLED        = true;  // soft start
constexpr uint8_t  RAMP_STEP           = 15;
constexpr uint16_t RAMP_TICK_MS        = 10;
constexpr bool     BRAKE_ON_STOP       = true;  // true = active brake, false = coast
constexpr int16_t  STEER_DELTA_PWM     = 35;    // veer away from a close side wall
// The IN1/IN2 wheel is mounted on the RIGHT side of this robot, so the sides are swapped.
// Wheel test (t): step 1 must spin the LEFT wheel; if it spins the right one, set false.
constexpr bool     MOTORS_SWAPPED       = true;
constexpr bool     LEFT_MOTOR_INVERTED  = false;
constexpr bool     RIGHT_MOTOR_INVERTED = false;

// ---- Fan ----
constexpr bool     FAN_ENABLED         = false;  // no fan fitted (set true if you add one)
constexpr uint8_t  FAN_DUTY            = 255;
constexpr uint32_t FAN_PWM_FREQ_HZ     = 20000;

// ---- Navigation ----
enum NavMode : uint8_t { MODE_ZIGZAG, MODE_BOUNCE };
constexpr NavMode  DEFAULT_MODE        = MODE_BOUNCE;   // BOUNCE = turn toward free space
constexpr bool     START_PAUSED        = false;
constexpr uint16_t START_DELAY_MS      = 5000;  // time to put the robot down
constexpr uint16_t SETTLE_MS           = 250;   // stand still before deciding
constexpr uint16_t MOVE_GAP_MS         = 150;   // pause between movements
constexpr uint16_t ANALYZE_TIMEOUT_MS  = 500;
constexpr uint16_t FRESH_TIMEOUT_MS    = 400;

// ---- Distances (cm) ----
constexpr float FRONT_SLOW_CM          = 25.0f;  // slow down
constexpr float FRONT_STOP_CM          = 10.0f;  // stop, end the pass / avoid
constexpr float FRONT_EMERGENCY_CM     = 6.0f;   // raw (unfiltered) reading, instant stop
constexpr float SIDE_AVOID_CM          = 7.0f;   // veer away from a side wall
constexpr float SIDE_CLEAR_CM          = 12.0f;  // zigzag: room needed to shift into the next lane
constexpr float TURN_CLEARANCE_CM      = 25.0f;  // bounce/escape: a side needs this to turn into
constexpr float BACKUP_TRIGGER_CM      = 15.0f;  // front closer than this -> back up before turning
constexpr float BACKUP_DISTANCE_CM     = 4.0f;
constexpr float REAR_MIN_CM            = 6.0f;   // never reverse closer than this to something
constexpr float POST_TURN_ADVANCE_CM   = 3.0f;   // the "move 3 cm after a turn" step
constexpr float DEFAULT_LANE_CM        = 20.0f;  // zigzag lane width (~ suction opening)
constexpr float TIE_BAND_CM            = 10.0f;
// BOUNCE mode thresholds
constexpr uint8_t BOUNCE_PWM           = 140;    // default forward speed; change live with  set speed <pwm>  then save
constexpr float BOUNCE_FRONT_SAFETY_CM = 20.0f;  // front obstacle -> stop, analyze, turn
constexpr float BOUNCE_SIDE_SAFETY_CM  = 8.0f;   // ONE side this close -> stop, turn away a little
constexpr float SIDE_NUDGE_DEG         = 25.0f;

// ---- Zigzag ----
constexpr int8_t   START_TURN_DIR      = +1;     // +1 = first lane shift RIGHT, -1 = LEFT
constexpr float    MIN_SHIFT_FRACTION  = 0.40f;  // shift shorter than this = blocked
constexpr uint16_t MIN_PASS_MS         = 800;    // pass shorter than this = blocked
constexpr uint8_t  MAX_BLOCKED_EVENTS  = 2;      // in a row -> escape turn
constexpr uint32_t MAX_PASS_MS         = 60000;  // cap on one straight pass
constexpr uint32_t DIRECTION_REFRESH_MS = 1800000UL; // every 30 min: escape turn (0 = off)

// ---- Turns / heading memory ----
constexpr float    TURN_ANGLE_DEG          = 90.0f;
constexpr float    TURN_AROUND_DEG         = 180.0f;
constexpr float    BLOCKED_HEADING_TOL_DEG = 35.0f;
constexpr uint32_t BLOCKED_MEMORY_MS       = 10000;
constexpr uint8_t  BLOCKED_MEMORY_SLOTS    = 4;
constexpr uint16_t QUICK_RETRIGGER_MS      = 700;
constexpr uint8_t  STUCK_LIMIT             = 4;
constexpr uint8_t  TRAPPED_ESCAPES         = 3;
constexpr uint16_t TRAPPED_PAUSE_MS        = 3000;

// ---- Ultrasonic ----
constexpr float    AIR_TEMP_C          = 25.0f;
constexpr float    US_MIN_CM           = 2.0f;
constexpr float    US_MAX_CM           = 400.0f;
constexpr uint16_t US_GAP_MS           = 35;     // quiet time between pings (lets room echoes die: no crosstalk)
constexpr uint8_t  US_MAX_FAILS        = 3;      // in a row -> sensor invalid
constexpr uint16_t US_STALE_MS         = 500;
constexpr uint16_t FRONT_FAULT_MS      = 1500;   // front invalid this long -> FAULT state
constexpr uint16_t FAULT_RECOVER_MS    = 600;

// ---- Lift (IR) ----
enum IrMode : uint8_t { IR_MODE_AUTO, IR_MODE_FLOOR_LOW, IR_MODE_FLOOR_HIGH };
constexpr IrMode   IR_MODE             = IR_MODE_AUTO;  // AUTO = learn the floor level at boot
constexpr uint16_t IR_CALIBRATION_MS   = 1000;
constexpr uint16_t LIFT_CONFIRM_MS     = 150;   // off-floor this long = lifted (filters wheel bumps / motor noise)
constexpr bool     LIFT_ENABLED        = true;  // false = ignore the IR sensors completely (no lift safety!)
constexpr bool     LIFT_REQUIRES_BOTH  = true;  // true: BOTH IR must lose the floor (a real lift); false: either one (also a cliff guard)
constexpr uint16_t LIFT_RESUME_MS      = 2000;

// ---- Flame (digital DO; sensitivity = module potentiometer) ----
constexpr bool     FLAME_ENABLED       = false;  // DISABLED for now - set true to re-enable fire protection
constexpr uint8_t  FLAME_ACTIVE_LEVEL  = LOW;    // most modules: DO LOW = flame
constexpr bool     FLAME_USE_PULLUP    = true;   // stops a loose wire from reading as fire
constexpr uint16_t FLAME_CONFIRM_MS    = 50;
constexpr bool     FIRE_LATCH          = true;   // stay stopped until  x  or EN/reset
constexpr uint16_t FIRE_CLEAR_MS       = 3000;   // only used when FIRE_LATCH = false
constexpr uint16_t FIRE_REPORT_MS      = 1000;

// ---- LDR ----
constexpr uint16_t LDR_RAW_DARK        = 100;
constexpr uint16_t LDR_RAW_BRIGHT      = 3800;
constexpr bool     LDR_INVERT          = false;
constexpr uint16_t LDR_SAMPLE_MS       = 500;

// ---- Wi-Fi console ----
constexpr bool     WIFI_ENABLED        = true;
const char* const  AP_SSID             = "RobotVacuum";
const char* const  AP_PASS             = "vacuum123";   // 8+ characters (WPA2)
constexpr uint16_t MANUAL_WATCHDOG_MS  = 2000;  // manual drive stops if the page goes quiet
constexpr uint16_t SNAPSHOT_MS         = 100;   // status copy for the web task
constexpr bool     WIFI_LOW_TX_POWER   = true;  // lower peak current: avoids brownout resets on weak 5 V
constexpr uint16_t MOTOR_TEST_STEP_MS  = 1200;  // "t" wheel test: time per step

// ---- Reporting ----
constexpr uint16_t STATUS_INTERVAL_MS  = 500;
constexpr uint32_t SERIAL_BAUD         = 115200;

// ---- Calibration defaults (tune with serial commands, then "save") ----
constexpr float    DEFAULT_MS_PER_CM        = 47.0f;  // at MANEUVER_PWM 130 (estimate - calibrate)
constexpr float    DEFAULT_MS_PER_DEG_LEFT  = 8.2f;   // at TURN_PWM 145 (~780 ms per 90 deg, estimate)
constexpr float    DEFAULT_MS_PER_DEG_RIGHT = 8.2f;
constexpr uint16_t DEFAULT_MOVE_COMP_MS     = 50;
constexpr uint16_t DEFAULT_TURN_COMP_MS     = 40;
constexpr float    DEFAULT_TRIM_LEFT        = 1.05f;  // left wheel a little faster
constexpr float    DEFAULT_TRIM_RIGHT       = 1.20f;  // right wheel (IN1/IN2) is slower
constexpr uint32_t CAL_RUN_MS               = 2000;

// ---- Derived ----
constexpr float    CM_PER_ECHO_US = (331.3f + 0.606f * AIR_TEMP_C) * 100.0f / 1000000.0f / 2.0f;
constexpr uint32_t US_TIMEOUT_US  = (uint32_t)(US_MAX_CM / CM_PER_ECHO_US) + 1000UL;

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  #define LEDC_API_V3 1
#else
  #define LEDC_API_V3 0
#endif

// ============================================================================
// 3) TYPES & GLOBAL STATE
// ============================================================================
enum SysState : uint8_t { SYS_BOOT, SYS_RUNNING, SYS_PAUSED, SYS_LIFTED, SYS_FIRE, SYS_SENSOR_FAULT, SYS_MANUAL };
const char* const SYS_NAMES[] = {"BOOT", "RUN", "PAUSED", "LIFTED", "FIRE", "US-FAULT", "MANUAL"};

enum UsIndex : uint8_t { US_FRONT = 0, US_LEFT, US_RIGHT, US_REAR, US_COUNT };
enum UsPhase : uint8_t { US_TRIGGER, US_WAIT, US_GAP };

struct UltrasonicSensor {
  const char* name;
  uint8_t trig;
  uint8_t echo;
  volatile bool armed;
  volatile bool rose;
  volatile bool fell;
  volatile uint32_t tRise;
  volatile uint32_t tFall;
  float ring[3];
  uint8_t count;
  uint8_t head;
  float raw;
  float prevRaw;            // previous sample: "very close" needs 2 in a row
  float filtered;
  bool valid;
  uint8_t fails;
  uint32_t lastValidMs;
  uint32_t totalFails;
};
UltrasonicSensor us[US_COUNT];

constexpr UsIndex US_SCHEDULE[] = {US_FRONT, US_LEFT, US_FRONT, US_RIGHT, US_FRONT, US_REAR};
constexpr uint8_t US_SCHEDULE_LEN = sizeof(US_SCHEDULE) / sizeof(US_SCHEDULE[0]);
UsPhase  usPhase = US_TRIGGER;
uint8_t  usPos = 0;
uint32_t usT0us = 0;
uint32_t usGapStartMs = 0;

enum GroundState : uint8_t { GROUND_ON_FLOOR, GROUND_LIFTED, GROUND_RETURNING };
GroundState groundState = GROUND_ON_FLOOR;
uint8_t  irFloorLevel[2] = {LOW, LOW};
bool     irOff[2] = {false, false};
bool     irOffPending = false;
uint32_t irOffSinceMs = 0;
uint32_t floorSinceMs = 0;
uint32_t liftCount = 0;

bool     flameRaw[2] = {false, false};
bool     flamePending = false;
uint32_t flameSinceMs = 0;
bool     fireActive = false;
uint32_t fireLastSeenMs = 0;
uint32_t fireLastReportMs = 0;
uint32_t fireEvents = 0;

uint16_t ldrRaw = 0;
uint8_t  ldrPercent = 0;
uint32_t lastLdrMs = 0;

int16_t  motorCur[2] = {0, 0};      // 0 = left, 1 = right (signed, -255..255)
int16_t  motorTarget[2] = {0, 0};
uint32_t motorLastTick = 0;
uint32_t kickUntilMs[2] = {0, 0};   // for the console's "kick" indicator
uint16_t irFlipCount = 0, irFlipsPerSec = 0;
uint32_t irFlipWindowMs = 0;
bool     irLastLevel[2] = {false, false};
bool     fanOn = false;

enum MotionType : uint8_t {
  MOTION_IDLE, MOTION_DRIVE,
  MOTION_FORWARD, MOTION_BACKWARD, MOTION_PIVOT_LEFT, MOTION_PIVOT_RIGHT
};
struct MotionCtl { MotionType type; uint32_t startMs; uint32_t durationMs; };
MotionCtl motion = {MOTION_IDLE, 0, 0};

struct Calibration {
  float msPerCm;
  float msPerDegLeft;
  float msPerDegRight;
  uint16_t moveCompMs;
  uint16_t turnCompMs;
  float trimLeft;
  float trimRight;
  float laneCm;
  uint8_t minLeft;          // per-wheel minimum PWM (stall point + margin)
  uint8_t minRight;
  uint8_t fwdPwm;           // forward driving speed ("set speed")
};
Calibration cal;
Preferences prefs;

enum NavState : uint8_t {
  NAV_START, NAV_WAIT_READINGS, NAV_FORWARD, NAV_STOPPING, NAV_DECIDE, NAV_BACKUP,
  NAV_TURN, NAV_WAIT_TURN, NAV_POST_TURN_CHECK, NAV_SHIFT, NAV_ADVANCE, NAV_GAP
};
const char* const NAV_NAMES[] = {
  "START", "WAIT-US", "FORWARD", "STOPPING", "DECIDE", "BACKUP",
  "TURN", "TURNING", "CHECK", "LANE-SHIFT", "ADVANCE-3CM", "GAP"
};

enum Action : uint8_t { ACT_NONE, ACT_TURN_LEFT, ACT_TURN_RIGHT };
enum TurnPurpose : uint8_t { TP_AVOID, TP_ZZ_TURN1, TP_ZZ_TURN2, TP_ZZ_UTURN };

struct Decision {
  Action action;
  float degrees;
  bool backupFirst;
  TurnPurpose purpose;
  const char* reason;
};

struct BlockedHeading { float heading; uint32_t atMs; bool used; };

struct NavContext {
  NavMode mode;
  NavState state;
  NavState afterGap;
  uint32_t stateMs;
  uint32_t markMs;
  uint32_t forwardStartMs;
  uint32_t forwardRunMs;
  uint32_t runStartMs;
  uint16_t gapMs;
  Decision pending;
  float heading;              // dead-reckoned, deg, CCW positive
  Action lastTurn;
  uint8_t quickCount;
  uint8_t escapes;
  BlockedHeading blocked[BLOCKED_MEMORY_SLOTS];
  uint8_t blockedIdx;
  uint32_t obstacleEvents;
  // zigzag
  int8_t turnDir;             // +1 = next lane is to the RIGHT, -1 = LEFT (robot-relative)
  uint8_t blockedEvents;
  uint16_t laneCount;
  uint16_t edgeTurns;
  bool forceEscape;
  uint32_t shiftExpectedMs;
};
NavContext nav;

SysState sysState = SYS_BOOT;
bool     userPaused = false;
bool     manualMode = false;   // console manual drive
bool     manualFan = false;
bool     verbose = false;
volatile uint32_t lastClientMs = 0;   // written by the web task
uint32_t bootReadyMs = 0;
bool     frontFault = false;
bool     frontBadTiming = false;
uint32_t frontBadSinceMs = 0;
bool     frontGoodTiming = false;
uint32_t frontGoodSinceMs = 0;
uint32_t lastStatusMs = 0;
uint32_t loopMaxUs = 0;
char     cmdBuf[48];
uint8_t  cmdLen = 0;

// ============================================================================
// 4) HELPERS
// ============================================================================
float wrap360(float a) {
  while (a >= 360.0f) a -= 360.0f;
  while (a < 0.0f) a += 360.0f;
  return a;
}
float angleDiff(float a, float b) {
  const float d = wrap360(a - b);
  return d > 180.0f ? 360.0f - d : d;
}
const char* actionName(Action a) {
  return a == ACT_TURN_LEFT ? "LEFT" : (a == ACT_TURN_RIGHT ? "RIGHT" : "NONE");
}
bool motorsAllowed() { return groundState == GROUND_ON_FLOOR && !fireActive; }

// ============================================================================
// 5) PWM + MOTORS  (L298N with jumpers ON: PWM on IN1..IN4)
// ============================================================================
constexpr uint8_t CH_IN1 = 0, CH_IN2 = 1, CH_IN3 = 2, CH_IN4 = 3, CH_FAN = 4;

void pwmBegin(uint8_t pin, uint8_t ch, uint32_t freq) {
#if LEDC_API_V3
  (void)ch;
  ledcAttach(pin, freq, PWM_BITS);
#else
  ledcSetup(ch, freq, PWM_BITS);
  ledcAttachPin(pin, ch);
#endif
}
void pwmOut(uint8_t pin, uint8_t ch, uint32_t duty) {
#if LEDC_API_V3
  (void)ch;
  ledcWrite(pin, duty);
#else
  (void)pin;
  ledcWrite(ch, duty);
#endif
}

void motorWriteRaw(uint8_t m, int16_t spd) {        // m: 0 = physical LEFT wheel, 1 = RIGHT
  const bool in12 = ((m == 0) != MOTORS_SWAPPED);    // which L298N channel drives this side
  const uint8_t pa = in12 ? PIN_IN1 : PIN_IN3, pb = in12 ? PIN_IN2 : PIN_IN4;
  const uint8_t ca = in12 ? CH_IN1 : CH_IN3,   cb = in12 ? CH_IN2 : CH_IN4;
  if (m == 0 ? LEFT_MOTOR_INVERTED : RIGHT_MOTOR_INVERTED) spd = -spd;
  spd = constrain(spd, (int16_t)-255, (int16_t)255);
  if (spd > 0)          { pwmOut(pa, ca, spd); pwmOut(pb, cb, 0); }
  else if (spd < 0)     { pwmOut(pa, ca, 0);   pwmOut(pb, cb, -spd); }
  else if (BRAKE_ON_STOP) { pwmOut(pa, ca, 255); pwmOut(pb, cb, 255); }  // both HIGH = brake
  else                  { pwmOut(pa, ca, 0);   pwmOut(pb, cb, 0); }      // both LOW = coast
}

void motorApply() {
  motorWriteRaw(0, motorCur[0]);
  motorWriteRaw(1, motorCur[1]);
}

void motorHardStop() {
  motorTarget[0] = motorTarget[1] = 0;
  motorCur[0] = motorCur[1] = 0;
  motorApply();
}

uint8_t minPwm(uint8_t m) { return m == 0 ? cal.minLeft : cal.minRight; }

int16_t applyTrim(int16_t v, float trim, uint8_t minP) {
  if (v == 0) return 0;
  long t = lroundf(v * trim);
  t = constrain(t, -255L, 255L);
  if (labs(t) < minP) t = (t > 0) ? (long)minP : -(long)minP;
  return (int16_t)t;
}

void motorSet(int16_t left, int16_t right) {
  if (!motorsAllowed()) { motorHardStop(); return; }
  motorTarget[0] = applyTrim(left, cal.trimLeft, cal.minLeft);
  motorTarget[1] = applyTrim(right, cal.trimRight, cal.minRight);
  if (!RAMP_ENABLED) {
    motorCur[0] = motorTarget[0];
    motorCur[1] = motorTarget[1];
    motorApply();
  }
}

int16_t rampToward(int16_t cur, int16_t tgt, uint8_t minP) {
  if (cur == tgt) return cur;
  if (tgt == 0) return 0;
  if ((cur > 0 && tgt < 0) || (cur < 0 && tgt > 0)) return 0;   // reverse through zero
  if (abs(tgt) < abs(cur)) return tgt;                          // slowing: immediate
  const int16_t sign = tgt > 0 ? 1 : -1;
  if (cur == 0) {                                               // kick-start at the wheel minimum
    const int16_t mag = abs(tgt);
    return sign * (mag < (int16_t)minP ? mag : (int16_t)minP);
  }
  int16_t d = tgt - cur;
  d = constrain(d, (int16_t)-RAMP_STEP, (int16_t)RAMP_STEP);
  return cur + d;
}

void motorUpdate() {
  const uint32_t now = millis();
  if (!RAMP_ENABLED || now - motorLastTick < RAMP_TICK_MS) return;
  motorLastTick = now;
  bool changed = false;
  for (uint8_t i = 0; i < 2; i++) {
    const int16_t n = rampToward(motorCur[i], motorTarget[i], minPwm(i));
    if (n != motorCur[i]) {
      if (motorCur[i] == 0 && n != 0) kickUntilMs[i] = now + 150;
      motorCur[i] = n;
      changed = true;
    }
  }
  if (changed) motorApply();
}

void setFan(bool on) {
  on = on && FAN_ENABLED;
  if (on == fanOn) return;
  fanOn = on;
  pwmOut(PIN_FAN, CH_FAN, on ? FAN_DUTY : 0);
}

// ============================================================================
// 6) MOTION ENGINE  (non-blocking; timed moves use the calibration)
// ============================================================================
bool isMoving() { return motion.type >= MOTION_FORWARD; }   // a timed move is running
uint32_t motionElapsed() { return millis() - motion.startMs; }

void stopMotors() {
  motorHardStop();
  motion.type = MOTION_IDLE;
}

void emergencyStop() {
  stopMotors();
  setFan(false);
}

void drive(int16_t left, int16_t right) {          // continuous, steerable
  if (!motorsAllowed()) { stopMotors(); return; }
  motorSet(left, right);
  motion.type = MOTION_DRIVE;
}

void moveForward() { drive(cal.fwdPwm, cal.fwdPwm); }   // forward speed (set speed)

// Console manual mode: raw PWM, no trim, no minimum, no ramp (for the min-PWM finder).
// The lift / fire interlock still applies.
void manualDrive(int16_t left, int16_t right) {
  if (!motorsAllowed()) { stopMotors(); return; }
  motorTarget[0] = motorCur[0] = constrain(left, (int16_t)-255, (int16_t)255);
  motorTarget[1] = motorCur[1] = constrain(right, (int16_t)-255, (int16_t)255);
  motorApply();
  motion.type = (left || right) ? MOTION_DRIVE : MOTION_IDLE;
}

bool startTimed(MotionType type, uint8_t pwm, uint32_t ms) {
  if (!motorsAllowed()) return false;
  const int16_t s = pwm;
  switch (type) {
    case MOTION_FORWARD:     motorSet( s,  s); break;
    case MOTION_BACKWARD:    motorSet(-s, -s); break;
    case MOTION_PIVOT_LEFT:  motorSet(-s,  s); break;
    case MOTION_PIVOT_RIGHT: motorSet( s, -s); break;
    default: return false;
  }
  motion.type = type;
  motion.startMs = millis();
  motion.durationMs = ms;
  return true;
}

uint32_t msForDistance(float cm) { return cal.moveCompMs + (uint32_t)lroundf(cm * cal.msPerCm); }
uint32_t msForTurn(float deg, bool left) {
  return cal.turnCompMs + (uint32_t)lroundf(deg * (left ? cal.msPerDegLeft : cal.msPerDegRight));
}
bool moveForwardDistance(float cm)  { return startTimed(MOTION_FORWARD,  MANEUVER_PWM, msForDistance(cm)); }
bool moveBackwardDistance(float cm) { return startTimed(MOTION_BACKWARD, MANEUVER_PWM, msForDistance(cm)); }
bool turnLeft(float deg)            { return startTimed(MOTION_PIVOT_LEFT,  TURN_PWM, msForTurn(deg, true)); }
bool turnRight(float deg)           { return startTimed(MOTION_PIVOT_RIGHT, TURN_PWM, msForTurn(deg, false)); }

void updateMotion() {
  if (motion.type != MOTION_IDLE && !motorsAllowed()) { emergencyStop(); return; }
  if (isMoving() && motionElapsed() >= motion.durationMs) stopMotors();
  motorUpdate();
}

// ---- Wheel test ("t"): each wheel alone, forward then back ----
uint8_t  motorTestStep = 0;      // 0 = off
uint32_t motorTestStepMs = 0;

void motorTestApply() {
  static const int16_t L[] = {0, 170, -170, 0, 0};
  static const int16_t R[] = {0, 0, 0, 170, -170};
  static const char* const what[] = {"", "LEFT wheel FORWARD", "LEFT wheel BACKWARD",
                                     "RIGHT wheel FORWARD", "RIGHT wheel BACKWARD"};
  Serial.printf("[TEST %u/4] %s\n", (unsigned)motorTestStep, what[motorTestStep]);
  manualDrive(L[motorTestStep], R[motorTestStep]);
}

void startMotorTest() {
  motorTestStep = 1;
  motorTestStepMs = millis();
  Serial.println(F("[TEST] Wheel test. Lifting stops the motors, so stand the chassis on a box or cup:"));
  Serial.println(F("[TEST] wheels spin in the air while the IR sensors still see the box."));
  motorTestApply();
}

void updateMotorTest() {
  if (!motorTestStep) return;
  if (!motorsAllowed()) { motorTestStep = 0; stopMotors(); Serial.println(F("[TEST] Aborted: lifted or fire")); return; }
  if (millis() - motorTestStepMs < MOTOR_TEST_STEP_MS) return;
  motorTestStepMs = millis();
  if (++motorTestStep > 4) {
    motorTestStep = 0;
    stopMotors();
    Serial.println(F("[TEST] Done. A step where the wheel did NOT move = check that motor's wires, its L298N"));
    Serial.println(F("[TEST] channel, and that the ENA (left) / ENB (right) jumper is ON."));
    return;
  }
  motorTestApply();
}

// ============================================================================
// 7) ULTRASONIC  (interrupt-timed, one sensor at a time, median filter)
// ============================================================================
void IRAM_ATTR usEchoISR(void* arg) {
  UltrasonicSensor* s = static_cast<UltrasonicSensor*>(arg);
  if (!s->armed) return;
  const uint32_t t = micros();
  if (gpio_get_level((gpio_num_t)s->echo)) {
    // only the FIRST rising edge counts: a GPIO36/39 glitch during the pulse
    // shows up as a second "rise" and must not move the start time
    if (!s->rose) { s->tRise = t; s->rose = true; }
  } else if (s->rose && !s->fell) {
    s->tFall = t;
    s->fell = true;
    s->armed = false;
  }
}

void setupUltrasonics() {
  const char* names[US_COUNT] = {"FRONT", "LEFT", "RIGHT", "REAR"};
  const uint8_t trig[US_COUNT] = {PIN_US_FRONT_TRIG, PIN_US_LEFT_TRIG, PIN_US_RIGHT_TRIG, PIN_US_REAR_TRIG};
  const uint8_t echo[US_COUNT] = {PIN_US_FRONT_ECHO, PIN_US_LEFT_ECHO, PIN_US_RIGHT_ECHO, PIN_US_REAR_ECHO};
  for (uint8_t i = 0; i < US_COUNT; i++) {
    UltrasonicSensor& s = us[i];
    s.name = names[i];
    s.trig = trig[i];
    s.echo = echo[i];
    s.armed = s.rose = s.fell = false;
    s.count = s.head = s.fails = 0;
    s.raw = s.filtered = US_MAX_CM;
    s.valid = false;
    s.lastValidMs = 0;
    s.totalFails = 0;
    pinMode(s.trig, OUTPUT);
    digitalWrite(s.trig, LOW);
    pinMode(s.echo, INPUT);
    attachInterruptArg(s.echo, usEchoISR, &us[i], CHANGE);
  }
}

float median3(float a, float b, float c) {
  const float lo = a < b ? a : b, hi = a < b ? b : a;
  return c < lo ? lo : (c > hi ? hi : c);
}

void usAccept(UltrasonicSensor& s, float cm) {
  s.ring[s.head] = cm;
  s.head = (s.head + 1) % 3;
  if (s.count < 3) s.count++;
  if (s.count == 1)      s.filtered = cm;
  else if (s.count == 2) s.filtered = min(s.ring[0], s.ring[1]);   // conservative: nearer value
  else                   s.filtered = median3(s.ring[0], s.ring[1], s.ring[2]);
  s.prevRaw = (s.count >= 2) ? s.raw : cm;
  s.raw = cm;
  s.lastValidMs = millis();
  if (!s.valid && s.fails >= US_MAX_FAILS) Serial.printf("[US] %s sensor recovered\n", s.name);
  s.fails = 0;
  s.valid = true;
}

void usFail(UltrasonicSensor& s, const char* why) {
  s.totalFails++;
  if (s.fails < 255) s.fails++;
  if (s.valid && s.fails >= US_MAX_FAILS) {
    s.valid = false;
    Serial.printf("[US] %s sensor invalid (%s) - check 5V, GND, divider, ECHO pin\n", s.name, why);
  }
}

void usProcess(UltrasonicSensor& s) {
  if (s.rose && s.fell) {
    float cm = (float)(uint32_t)(s.tFall - s.tRise) * CM_PER_ECHO_US;
    if (cm < US_MIN_CM) cm = US_MIN_CM;     // blind zone -> treat as "very close"
    if (cm > US_MAX_CM) cm = US_MAX_CM;
    usAccept(s, cm);
  } else if (s.rose) {
    usAccept(s, US_MAX_CM);                 // pulse still high at timeout: nothing in range
  } else {
    usFail(s, "no echo pulse");
  }
}

void usStartGap() {
  usGapStartMs = millis();
  usPhase = US_GAP;
}

void readUltrasonicSensors() {
  UltrasonicSensor& s = us[US_SCHEDULE[usPos]];
  switch (usPhase) {
    case US_TRIGGER:
      if (digitalRead(s.echo) == HIGH) {     // previous echo still running
        usFail(s, "echo line stuck HIGH");
        usStartGap();
        break;
      }
      s.rose = false;
      s.fell = false;
      s.armed = true;
      digitalWrite(s.trig, LOW);  delayMicroseconds(2);
      digitalWrite(s.trig, HIGH); delayMicroseconds(10);
      digitalWrite(s.trig, LOW);
      usT0us = micros();
      usPhase = US_WAIT;
      break;
    case US_WAIT:
      if (s.fell || (uint32_t)(micros() - usT0us) >= US_TIMEOUT_US) {
        s.armed = false;
        usProcess(s);
        usStartGap();
      }
      break;
    case US_GAP:
      if (millis() - usGapStartMs >= US_GAP_MS) {
        usPos = (usPos + 1) % US_SCHEDULE_LEN;
        usPhase = US_TRIGGER;
      }
      break;
  }
}

void resetUltrasonicFilters() {
  if (usPhase == US_WAIT) {                   // drop the ping in flight
    us[US_SCHEDULE[usPos]].armed = false;
    usStartGap();
  }
  for (uint8_t i = 0; i < US_COUNT; i++) { us[i].count = 0; us[i].head = 0; }
}

bool usValid(UsIndex i) {
  const UltrasonicSensor& s = us[i];
  return s.valid && s.count > 0 && (millis() - s.lastValidMs) < US_STALE_MS;
}
float getDistance(UsIndex i) { return usValid(i) ? us[i].filtered : 0.0f; }  // invalid = blocked
// Fast path, but a single stray echo can't fake it: the LARGER of the last two samples,
// so "very close" needs two close readings in a row.
float rawDistance(UsIndex i) { return usValid(i) ? max(us[i].raw, us[i].prevRaw) : 0.0f; }
bool isUsFresh(UsIndex i, uint32_t sinceMs) {
  return us[i].valid && us[i].count > 0 && (int32_t)(us[i].lastValidMs - sinceMs) >= 0;
}
bool allUsFresh(uint32_t sinceMs, bool includeRear) {
  for (uint8_t i = 0; i < US_COUNT; i++) {
    if (i == US_REAR && !includeRear) continue;
    if (!us[i].valid && us[i].fails >= US_MAX_FAILS) continue;   // dead sensor reads as blocked
    if (!isUsFresh((UsIndex)i, sinceMs)) return false;
  }
  return true;
}

// ============================================================================
// 8) LIFT DETECTION  (highest priority)
// ============================================================================
void calibrateIrSensors() {
  if (IR_MODE == IR_MODE_FLOOR_LOW)  { irFloorLevel[0] = irFloorLevel[1] = LOW;  Serial.println(F("[IR] Fixed: LOW = floor")); return; }
  if (IR_MODE == IR_MODE_FLOOR_HIGH) { irFloorLevel[0] = irFloorLevel[1] = HIGH; Serial.println(F("[IR] Fixed: HIGH = floor")); return; }
  Serial.println(F("[IR] Auto-calibration: keep the robot ON THE FLOOR for 1 s..."));
  const uint8_t pins[2] = {PIN_IR_LEFT, PIN_IR_RIGHT};
  uint32_t highs[2] = {0, 0}, samples = 0;
  const uint32_t t0 = millis();
  while (millis() - t0 < IR_CALIBRATION_MS) {      // one-time; motors are off
    for (uint8_t i = 0; i < 2; i++) if (digitalRead(pins[i]) == HIGH) highs[i]++;
    samples++;
    delay(2);
  }
  for (uint8_t i = 0; i < 2; i++) {
    const float ratio = (float)highs[i] / (float)samples;
    if (ratio >= 0.9f)      irFloorLevel[i] = HIGH;
    else if (ratio <= 0.1f) irFloorLevel[i] = LOW;
    else {
      irFloorLevel[i] = LOW;
      Serial.printf("[IR] WARNING: %s sensor unstable (%.0f%% HIGH) - adjust its potentiometer\n",
                    i == 0 ? "LEFT" : "RIGHT", ratio * 100.0f);
    }
    Serial.printf("[IR] %s: floor = %s\n", i == 0 ? "LEFT " : "RIGHT", irFloorLevel[i] == HIGH ? "HIGH" : "LOW");
  }
  if (irFloorLevel[0] != irFloorLevel[1])
    Serial.println(F("[IR] WARNING: sensors disagree - check both see the floor, then pause and send  i"));
}

void checkGroundSafety() {
  const uint32_t now = millis();
  irOff[0] = digitalRead(PIN_IR_LEFT)  != irFloorLevel[0];
  irOff[1] = digitalRead(PIN_IR_RIGHT) != irFloorLevel[1];
  const bool anyOff = LIFT_REQUIRES_BOTH ? (irOff[0] && irOff[1]) : (irOff[0] || irOff[1]);
  const bool bothFloor = !irOff[0] && !irOff[1];
  for (uint8_t i = 0; i < 2; i++) {                 // signal-quality counter for the console
    if (irOff[i] != irLastLevel[i]) { irFlipCount++; irLastLevel[i] = irOff[i]; }
  }
  if (now - irFlipWindowMs >= 1000) { irFlipsPerSec = irFlipCount; irFlipCount = 0; irFlipWindowMs = now; }
  if (!LIFT_ENABLED) { groundState = GROUND_ON_FLOOR; irOffPending = false; return; }   // IR still shown, never stops
  if (anyOff) { if (!irOffPending) { irOffPending = true; irOffSinceMs = now; } }
  else irOffPending = false;

  switch (groundState) {
    case GROUND_ON_FLOOR:
      if (irOffPending && now - irOffSinceMs >= LIFT_CONFIRM_MS) {
        emergencyStop();
        groundState = GROUND_LIFTED;
        liftCount++;
        Serial.printf("[SAFETY] LIFTED (IR L:%s R:%s) -> motors + fan OFF\n",
                      irOff[0] ? "AIR" : "floor", irOff[1] ? "AIR" : "floor");
      }
      break;
    case GROUND_LIFTED:
      if (bothFloor) {
        groundState = GROUND_RETURNING;
        floorSinceMs = now;
        Serial.printf("[SAFETY] Floor seen - resuming in %u ms if stable\n", (unsigned)LIFT_RESUME_MS);
      }
      break;
    case GROUND_RETURNING:
      if (!bothFloor) {
        groundState = GROUND_LIFTED;
      } else if (now - floorSinceMs >= LIFT_RESUME_MS) {
        groundState = GROUND_ON_FLOOR;
        Serial.println(F("[SAFETY] Ground contact stable -> motors re-enabled"));
      }
      break;
  }
  if (groundState != GROUND_ON_FLOOR && motion.type != MOTION_IDLE) emergencyStop();
}

// ============================================================================
// 9) FLAME
// ============================================================================
void checkFlameSensors() {
  if (!FLAME_ENABLED) return;
  const uint32_t now = millis();
  flameRaw[0] = digitalRead(PIN_FLAME_1) == FLAME_ACTIVE_LEVEL;
  flameRaw[1] = digitalRead(PIN_FLAME_2) == FLAME_ACTIVE_LEVEL;
  const bool any = flameRaw[0] || flameRaw[1];
  if (any) { if (!flamePending) { flamePending = true; flameSinceMs = now; } }
  else flamePending = false;
  const bool confirmed = flamePending && now - flameSinceMs >= FLAME_CONFIRM_MS;
  if (confirmed) fireLastSeenMs = now;

  if (confirmed && !fireActive) {
    fireActive = true;
    fireEvents++;
    emergencyStop();
    fireLastReportMs = now;
    Serial.printf("\n[FIRE] !!! FLAME DETECTED (sensor %s) -> ROBOT STOPPED%s\n",
                  flameRaw[0] && flameRaw[1] ? "1+2" : (flameRaw[0] ? "1" : "2"),
                  FIRE_LATCH ? ". Send  x  or press EN after the hazard is cleared." : "");
  } else if (fireActive) {
    if (!any && !FIRE_LATCH && now - fireLastSeenMs >= FIRE_CLEAR_MS) {
      fireActive = false;
      Serial.println(F("[FIRE] Flame gone - alarm cleared"));
    } else if (now - fireLastReportMs >= FIRE_REPORT_MS) {
      fireLastReportMs = now;
      Serial.printf("[FIRE] Alarm active (%s)\n", any ? "flame present" : "flame gone - send x to reset");
    }
  }
}

// ============================================================================
// 10) LIGHT SENSOR  (report only; ADC is read ONLY between pings)
// ============================================================================
// ESP32 errata: powering the SAR ADC can glitch GPIO36/39 (front and rear ECHO).
// Reading only in the ultrasonic gap means no echo is being timed when it happens.
void readLightSensor() {
  const uint32_t now = millis();
  if (now - lastLdrMs < LDR_SAMPLE_MS || usPhase != US_GAP) return;
  lastLdrMs = now;
  uint32_t sum = 0;
  for (uint8_t i = 0; i < 16; i++) sum += analogRead(PIN_LDR);
  ldrRaw = sum / 16;
  long pct = map((long)ldrRaw, (long)LDR_RAW_DARK, (long)LDR_RAW_BRIGHT, 0L, 100L);
  pct = constrain(pct, 0L, 100L);
  if (LDR_INVERT) pct = 100 - pct;
  ldrPercent = (uint8_t)pct;
}
uint16_t getLightRaw() { return ldrRaw; }
uint8_t  getLightPercent() { return ldrPercent; }

// ============================================================================
// 11) CALIBRATION STORAGE (NVS)
// ============================================================================
void loadCalibrationDefaults() {
  cal.msPerCm = DEFAULT_MS_PER_CM;
  cal.msPerDegLeft = DEFAULT_MS_PER_DEG_LEFT;
  cal.msPerDegRight = DEFAULT_MS_PER_DEG_RIGHT;
  cal.moveCompMs = DEFAULT_MOVE_COMP_MS;
  cal.turnCompMs = DEFAULT_TURN_COMP_MS;
  cal.trimLeft = DEFAULT_TRIM_LEFT;
  cal.trimRight = DEFAULT_TRIM_RIGHT;
  cal.laneCm = DEFAULT_LANE_CM;
  cal.minLeft = MIN_PWM;
  cal.minRight = MIN_PWM;
  cal.fwdPwm = BOUNCE_PWM;
}

void loadCalibration() {
  loadCalibrationDefaults();
  if (!prefs.begin("vacuum2", true)) return;
  cal.msPerCm       = prefs.getFloat("mspcm", cal.msPerCm);
  cal.msPerDegLeft  = prefs.getFloat("degl", cal.msPerDegLeft);
  cal.msPerDegRight = prefs.getFloat("degr", cal.msPerDegRight);
  cal.moveCompMs    = prefs.getUShort("mcomp", cal.moveCompMs);
  cal.turnCompMs    = prefs.getUShort("tcomp", cal.turnCompMs);
  cal.trimLeft      = prefs.getFloat("triml", cal.trimLeft);
  cal.trimRight     = prefs.getFloat("trimr", cal.trimRight);
  cal.laneCm        = prefs.getFloat("lane", cal.laneCm);
  cal.minLeft       = prefs.getUChar("minl", cal.minLeft);
  cal.minRight      = prefs.getUChar("minr", cal.minRight);
  cal.fwdPwm        = prefs.getUChar("spd", cal.fwdPwm);
  prefs.end();
}

void saveCalibration() {
  prefs.begin("vacuum2", false);
  prefs.putFloat("mspcm", cal.msPerCm);
  prefs.putFloat("degl", cal.msPerDegLeft);
  prefs.putFloat("degr", cal.msPerDegRight);
  prefs.putUShort("mcomp", cal.moveCompMs);
  prefs.putUShort("tcomp", cal.turnCompMs);
  prefs.putFloat("triml", cal.trimLeft);
  prefs.putFloat("trimr", cal.trimRight);
  prefs.putFloat("lane", cal.laneCm);
  prefs.putUChar("minl", cal.minLeft);
  prefs.putUChar("minr", cal.minRight);
  prefs.putUChar("spd", cal.fwdPwm);
  prefs.end();
  Serial.println(F("[CAL] Saved to flash"));
}

void printCalibration() {
  Serial.printf("[CAL] speed=%u mspcm=%.2f degl=%.2f degr=%.2f mcomp=%u tcomp=%u triml=%.2f trimr=%.2f lane=%.1f minl=%u minr=%u\n",
                (unsigned)cal.fwdPwm,
                cal.msPerCm, cal.msPerDegLeft, cal.msPerDegRight, (unsigned)cal.moveCompMs,
                (unsigned)cal.turnCompMs, cal.trimLeft, cal.trimRight, cal.laneCm,
                (unsigned)cal.minLeft, (unsigned)cal.minRight);
  Serial.printf("[CAL] 3 cm = %lu ms | lane = %lu ms | 90 L = %lu ms | 90 R = %lu ms\n",
                (unsigned long)msForDistance(POST_TURN_ADVANCE_CM), (unsigned long)msForDistance(cal.laneCm),
                (unsigned long)msForTurn(90, true), (unsigned long)msForTurn(90, false));
}

// ============================================================================
// 12) NAVIGATION
// ============================================================================
void navEnter(NavState s) {
  if (verbose && s != nav.state) Serial.printf("[NAV] %s -> %s\n", NAV_NAMES[nav.state], NAV_NAMES[s]);
  nav.state = s;
  nav.stateMs = millis();
  if (s == NAV_FORWARD) nav.forwardStartMs = nav.stateMs;
}

void navGapThen(NavState next, uint16_t ms) {
  nav.afterGap = next;
  nav.gapMs = ms;
  navEnter(NAV_GAP);
}

void zigzagReset() {
  nav.turnDir = START_TURN_DIR;
  nav.blockedEvents = 0;
  nav.laneCount = 0;
  nav.edgeTurns = 0;
}

void navReset() {
  nav.state = NAV_START;
  nav.stateMs = millis();
  nav.runStartMs = nav.stateMs;
  nav.quickCount = 0;
  nav.escapes = 0;
  nav.forceEscape = false;
  for (uint8_t i = 0; i < BLOCKED_MEMORY_SLOTS; i++) nav.blocked[i].used = false;
}

void navStopForObstacle(const char* why) {
  stopMotors();
  const uint32_t now = millis();
  nav.forwardRunMs = now - nav.forwardStartMs;
  nav.markMs = now;
  nav.obstacleEvents++;
  Serial.printf("[NAV] %s (after %lu ms) -> stop & decide\n", why, (unsigned long)nav.forwardRunMs);
  resetUltrasonicFilters();
  navEnter(NAV_STOPPING);
}

void rememberBlockedHeading(float h) {
  nav.blocked[nav.blockedIdx] = {h, (uint32_t)millis(), true};
  nav.blockedIdx = (nav.blockedIdx + 1) % BLOCKED_MEMORY_SLOTS;
}

bool headingRecentlyBlocked(float h) {
  const uint32_t now = millis();
  for (uint8_t i = 0; i < BLOCKED_MEMORY_SLOTS; i++) {
    const BlockedHeading& b = nav.blocked[i];
    if (b.used && now - b.atMs < BLOCKED_MEMORY_MS && angleDiff(h, b.heading) <= BLOCKED_HEADING_TOL_DEG) return true;
  }
  return false;
}

bool backupWanted(float F, float B) {
  return F < BACKUP_TRIGGER_CM && B > BACKUP_DISTANCE_CM + REAR_MIN_CM;
}

// Free-space decision (BOUNCE mode, and the zigzag escape). force = turn even if the front is clear.
Decision decideAvoidance(bool force) {
  const float F = getDistance(US_FRONT), L = getDistance(US_LEFT);
  const float R = getDistance(US_RIGHT), B = getDistance(US_REAR);
  Decision d = {ACT_NONE, 0.0f, false, TP_AVOID, "path clear"};
  if (!force && F > BOUNCE_FRONT_SAFETY_CM) {
    // front clear: only one side too close -> small turn away from it
    const bool lClose = usValid(US_LEFT) && L < BOUNCE_SIDE_SAFETY_CM;
    const bool rClose = usValid(US_RIGHT) && R < BOUNCE_SIDE_SAFETY_CM;
    if (lClose && !rClose) d = {ACT_TURN_RIGHT, SIDE_NUDGE_DEG, false, TP_AVOID, "left side too close -> turn right a little"};
    else if (rClose && !lClose) d = {ACT_TURN_LEFT, SIDE_NUDGE_DEG, false, TP_AVOID, "right side too close -> turn left a little"};
    return d;
  }

  const bool quick = nav.forwardRunMs < QUICK_RETRIGGER_MS;
  if (quick) { if (nav.quickCount < 255) nav.quickCount++; }
  else       { nav.quickCount = 0; nav.escapes = 0; }

  d.backupFirst = backupWanted(F, B);
  d.degrees = TURN_ANGLE_DEG;
  const bool leftOpen = L >= TURN_CLEARANCE_CM, rightOpen = R >= TURN_CLEARANCE_CM;
  const bool leftMem  = headingRecentlyBlocked(wrap360(nav.heading + TURN_ANGLE_DEG));
  const bool rightMem = headingRecentlyBlocked(wrap360(nav.heading - TURN_ANGLE_DEG));
  rememberBlockedHeading(nav.heading);
  const Action roomier = L >= R ? ACT_TURN_LEFT : ACT_TURN_RIGHT;

  if (nav.quickCount >= STUCK_LIMIT) {
    nav.quickCount = 0;
    nav.escapes++;
    d.action = roomier; d.degrees = TURN_AROUND_DEG; d.reason = "stuck pattern -> 180 escape";
  } else if (!leftOpen && !rightOpen) {
    d.action = roomier; d.degrees = TURN_AROUND_DEG; d.reason = "front, left and right blocked -> 180";
  } else if (leftOpen && !rightOpen) {
    d.action = ACT_TURN_LEFT; d.reason = "only left is open";
    if (leftMem) { d.degrees = TURN_AROUND_DEG; d.reason = "only left open but just blocked -> 180"; }
  } else if (rightOpen && !leftOpen) {
    d.action = ACT_TURN_RIGHT; d.reason = "only right is open";
    if (rightMem) { d.degrees = TURN_AROUND_DEG; d.reason = "only right open but just blocked -> 180"; }
  } else if (leftMem != rightMem) {
    d.action = leftMem ? ACT_TURN_RIGHT : ACT_TURN_LEFT; d.reason = "avoiding a recently blocked direction";
  } else if (fabsf(L - R) <= TIE_BAND_CM) {
    d.action = nav.lastTurn == ACT_TURN_LEFT ? ACT_TURN_RIGHT : ACT_TURN_LEFT; d.reason = "similar space -> alternate";
  } else {
    d.action = roomier; d.reason = "more free space";
  }
  return d;
}

Decision zigzagEscape(const char* why) {
  Decision d = decideAvoidance(true);
  d.purpose = TP_AVOID;
  d.reason = why;
  nav.blockedEvents = 0;
  return d;
}

Decision decideZigzag() {
  const float F = getDistance(US_FRONT), B = getDistance(US_REAR);
  if (nav.forwardRunMs < MIN_PASS_MS) {
    nav.blockedEvents++;
    Serial.printf("[ZZ] Short pass -> blocked event %u\n", (unsigned)nav.blockedEvents);
  }
  if (nav.blockedEvents >= MAX_BLOCKED_EVENTS) return zigzagEscape("zigzag blocked -> free-space escape");

  const UsIndex side = nav.turnDir > 0 ? US_RIGHT : US_LEFT;
  Decision d = {ACT_NONE, TURN_ANGLE_DEG, backupWanted(F, B), TP_ZZ_TURN1, "next lane"};
  if (getDistance(side) >= SIDE_CLEAR_CM) {
    d.action = nav.turnDir > 0 ? ACT_TURN_RIGHT : ACT_TURN_LEFT;
    return d;
  }
  // The lane side is blocked: we reached the room edge.
  nav.blockedEvents++;
  if (nav.blockedEvents >= MAX_BLOCKED_EVENTS) return zigzagEscape("edge and pattern blocked -> escape");
  d.action = nav.turnDir > 0 ? ACT_TURN_LEFT : ACT_TURN_RIGHT;   // spin away from the blocked side
  d.degrees = TURN_AROUND_DEG;
  d.purpose = TP_ZZ_UTURN;
  d.reason = "room edge reached -> 180, sweep back the other way";
  return d;
}

void shiftFinished(bool blocked, uint32_t elapsed) {
  if (blocked && elapsed < (uint32_t)(MIN_SHIFT_FRACTION * nav.shiftExpectedMs)) {
    nav.blockedEvents++;
    Serial.printf("[ZZ] Lane shift blocked after %lu ms -> blocked event %u\n",
                  (unsigned long)elapsed, (unsigned)nav.blockedEvents);
  } else {
    nav.blockedEvents = 0;                    // a usable shift = progress
  }
  if (nav.blockedEvents >= MAX_BLOCKED_EVENTS) {
    nav.forceEscape = true;
    nav.forwardStartMs = millis();
    navStopForObstacle("lane shift blocked repeatedly");
    return;
  }
  nav.pending.action = nav.turnDir > 0 ? ACT_TURN_RIGHT : ACT_TURN_LEFT;
  nav.pending.degrees = TURN_ANGLE_DEG;
  nav.pending.backupFirst = false;
  nav.pending.purpose = TP_ZZ_TURN2;
  nav.pending.reason = "second 90 of the lane change";
  navGapThen(NAV_TURN, MOVE_GAP_MS);
}

bool frontBlockedNow() {
  return getDistance(US_FRONT) <= FRONT_STOP_CM || rawDistance(US_FRONT) <= FRONT_EMERGENCY_CM;
}

void autonomousNavigation() {
  const uint32_t now = millis();
  switch (nav.state) {
    case NAV_START:
      stopMotors();
      resetUltrasonicFilters();
      nav.markMs = now;
      navEnter(NAV_WAIT_READINGS);
      break;

    case NAV_WAIT_READINGS:
      if (allUsFresh(nav.markMs, false) || now - nav.stateMs >= FRESH_TIMEOUT_MS) {
        if (frontBlockedNow()) { nav.forwardStartMs = now; navStopForObstacle("blocked at start"); }
        else navEnter(NAV_FORWARD);
      }
      break;

    case NAV_FORWARD: {
      if (!usValid(US_FRONT)) { stopMotors(); break; }     // wait; FAULT state after FRONT_FAULT_MS
      if (nav.mode == MODE_BOUNCE) {                        // ---- bounce ----
        if (getDistance(US_FRONT) <= BOUNCE_FRONT_SAFETY_CM) {   // same median the decision uses
          navStopForObstacle("front obstacle"); break;
        }
        const bool lc = usValid(US_LEFT)  && getDistance(US_LEFT)  < BOUNCE_SIDE_SAFETY_CM;
        const bool rc = usValid(US_RIGHT) && getDistance(US_RIGHT) < BOUNCE_SIDE_SAFETY_CM;
        if (lc != rc) { navStopForObstacle(lc ? "left side obstacle" : "right side obstacle"); break; }
        if (DIRECTION_REFRESH_MS > 0 && now - nav.runStartMs >= DIRECTION_REFRESH_MS) nav.runStartMs = now;
        moveForward();
        break;
      }
      if (frontBlockedNow()) { navStopForObstacle("front obstacle"); break; }
      if (now - nav.forwardStartMs >= MAX_PASS_MS) { navStopForObstacle("max pass length"); break; }
      if (DIRECTION_REFRESH_MS > 0 && now - nav.runStartMs >= DIRECTION_REFRESH_MS) {
        nav.runStartMs = now;
        nav.forceEscape = true;
        navStopForObstacle("periodic direction change");
        break;
      }
      const int16_t base = getDistance(US_FRONT) <= FRONT_SLOW_CM ? (int16_t)(SLOW_PWM < cal.fwdPwm ? SLOW_PWM : cal.fwdPwm) : (int16_t)cal.fwdPwm;
      const bool lClose = usValid(US_LEFT)  && getDistance(US_LEFT)  < SIDE_AVOID_CM;
      const bool rClose = usValid(US_RIGHT) && getDistance(US_RIGHT) < SIDE_AVOID_CM;
      if (lClose && !rClose)      drive(base + STEER_DELTA_PWM, base - STEER_DELTA_PWM);  // veer right
      else if (rClose && !lClose) drive(base - STEER_DELTA_PWM, base + STEER_DELTA_PWM);  // veer left
      else if (base == cal.fwdPwm) moveForward();
      else                        drive(base, base);
      break;
    }

    case NAV_STOPPING:
      if (now - nav.stateMs >= SETTLE_MS &&
          (allUsFresh(nav.markMs, true) || now - nav.stateMs >= ANALYZE_TIMEOUT_MS)) navEnter(NAV_DECIDE);
      break;

    case NAV_DECIDE: {
      Decision d;
      if (nav.forceEscape) { nav.forceEscape = false; d = zigzagEscape("forced escape turn"); }
      else if (nav.mode == MODE_ZIGZAG) d = decideZigzag();
      else d = decideAvoidance(false);
      Serial.printf("[NAV] F:%.0f L:%.0f R:%.0f B:%.0f -> %s %.0f%s (%s)\n",
                    getDistance(US_FRONT), getDistance(US_LEFT), getDistance(US_RIGHT), getDistance(US_REAR),
                    actionName(d.action), d.degrees, d.backupFirst ? " after backing up" : "", d.reason);
      if (d.action == ACT_NONE) { navEnter(NAV_FORWARD); break; }
      nav.pending = d;
      if (nav.escapes >= TRAPPED_ESCAPES) {
        nav.escapes = 0;
        Serial.printf("[NAV] TRAPPED - waiting %u ms\n", (unsigned)TRAPPED_PAUSE_MS);
        navGapThen(NAV_START, TRAPPED_PAUSE_MS);
        break;
      }
      if (d.backupFirst && moveBackwardDistance(BACKUP_DISTANCE_CM)) navEnter(NAV_BACKUP);
      else navEnter(NAV_TURN);
      break;
    }

    case NAV_BACKUP:
      if (isMoving() && usValid(US_REAR) && getDistance(US_REAR) <= REAR_MIN_CM) stopMotors();
      if (!isMoving()) navGapThen(NAV_TURN, MOVE_GAP_MS);
      break;

    case NAV_TURN: {
      const bool ok = nav.pending.action == ACT_TURN_LEFT ? turnLeft(nav.pending.degrees)
                                                          : turnRight(nav.pending.degrees);
      navEnter(ok ? NAV_WAIT_TURN : NAV_START);
      break;
    }

    case NAV_WAIT_TURN:
      if (!isMoving()) {
        const float signedDeg = nav.pending.action == ACT_TURN_LEFT ? nav.pending.degrees : -nav.pending.degrees;
        nav.heading = wrap360(nav.heading + signedDeg);
        if (nav.pending.purpose == TP_AVOID && nav.pending.degrees >= TURN_ANGLE_DEG) nav.lastTurn = nav.pending.action;
        if (nav.pending.purpose == TP_ZZ_TURN2) {
          nav.turnDir = -nav.turnDir;          // zigzag: alternate every lane
          nav.laneCount++;
        } else if (nav.pending.purpose == TP_ZZ_UTURN) {
          nav.edgeTurns++;                     // FIX: turnDir is NOT flipped after an in-place 180,
          Serial.printf("[ZZ] Room edge #%u - sweeping back\n", (unsigned)nav.edgeTurns);  // so the sweep reverses
        }
        resetUltrasonicFilters();
        nav.markMs = now;
        navGapThen(NAV_POST_TURN_CHECK, MOVE_GAP_MS);
      }
      break;

    case NAV_POST_TURN_CHECK:
      if (isUsFresh(US_FRONT, nav.markMs) || now - nav.stateMs >= FRESH_TIMEOUT_MS) {
        if (nav.pending.purpose == TP_ZZ_TURN1) {
          if (getDistance(US_FRONT) <= FRONT_STOP_CM + 3.0f) { shiftFinished(true, 0); break; }
          nav.shiftExpectedMs = msForDistance(cal.laneCm);
          if (moveForwardDistance(cal.laneCm)) navEnter(NAV_SHIFT); else navEnter(NAV_START);
        } else if (frontBlockedNow() ||
                   (nav.mode == MODE_BOUNCE && getDistance(US_FRONT) <= BOUNCE_FRONT_SAFETY_CM)) {
          nav.forwardStartMs = now;
          navStopForObstacle("still blocked after turn");
        } else if (moveForwardDistance(POST_TURN_ADVANCE_CM)) {
          navEnter(NAV_ADVANCE);
        } else {
          navEnter(NAV_START);
        }
      }
      break;

    case NAV_SHIFT:
      if (isMoving()) {
        if (frontBlockedNow()) { const uint32_t el = motionElapsed(); stopMotors(); shiftFinished(true, el); }
      } else {
        shiftFinished(false, nav.shiftExpectedMs);
      }
      break;

    case NAV_ADVANCE:
      if (isMoving()) {
        if (usValid(US_FRONT) && rawDistance(US_FRONT) <= FRONT_EMERGENCY_CM) {
          nav.forwardStartMs = now;
          navStopForObstacle("too close during 3 cm move");
        }
      } else {
        navGapThen(NAV_FORWARD, MOVE_GAP_MS);
      }
      break;

    case NAV_GAP:
      if (now - nav.stateMs >= nav.gapMs) navEnter(nav.afterGap);
      break;
  }
}

// ============================================================================
// 13) SYSTEM STATE
// ============================================================================
void updateFrontFault() {
  const uint32_t now = millis();
  if (usValid(US_FRONT)) {
    frontBadTiming = false;
    if (frontFault) {
      if (!frontGoodTiming) { frontGoodTiming = true; frontGoodSinceMs = now; }
      if (now - frontGoodSinceMs >= FAULT_RECOVER_MS) {
        frontFault = false;
        Serial.println(F("[FAULT] Front sensor recovered"));
      }
    }
  } else {
    frontGoodTiming = false;
    if (!frontBadTiming) { frontBadTiming = true; frontBadSinceMs = now; }
    if (!frontFault && now - frontBadSinceMs >= FRONT_FAULT_MS) {
      frontFault = true;
      Serial.println(F("[FAULT] Front ultrasonic not responding - robot held until it recovers"));
    }
  }
}

void updateSystemState() {
  updateFrontFault();
  SysState want;
  if (groundState != GROUND_ON_FLOOR)             want = SYS_LIFTED;   // lift first
  else if (fireActive)                            want = SYS_FIRE;
  else if ((int32_t)(millis() - bootReadyMs) < 0) want = SYS_BOOT;
  else if (manualMode)                            want = SYS_MANUAL;
  else if (userPaused)                            want = SYS_PAUSED;
  else if (frontFault)                            want = SYS_SENSOR_FAULT;
  else                                            want = SYS_RUNNING;
  if (want == sysState) return;

  const SysState old = sysState;
  sysState = want;
  motorTestStep = 0;
  Serial.printf("[SYS] %s -> %s\n", SYS_NAMES[old], SYS_NAMES[want]);
  if (motion.type != MOTION_IDLE || old == SYS_RUNNING) stopMotors();
  if (want == SYS_LIFTED || want == SYS_FIRE || want == SYS_SENSOR_FAULT) emergencyStop();
  if (want == SYS_RUNNING) { navReset(); setFan(true); }
  else setFan(want == SYS_MANUAL && manualFan);
}

// ============================================================================
// 14) SERIAL: STATUS, HELP, COMMANDS
// ============================================================================
void fmtDist(UsIndex i, char* out, size_t n) {
  const UltrasonicSensor& s = us[i];
  if (!s.valid && s.fails >= US_MAX_FAILS) snprintf(out, n, "FAULT");
  else if (!usValid(i))                    snprintf(out, n, "--");
  else if (s.filtered >= US_MAX_CM)        snprintf(out, n, "%d+", (int)US_MAX_CM);
  else                                     snprintf(out, n, "%.0f", s.filtered);
}

void printStatusLine() {
  char f[8], l[8], r[8], b[8];
  fmtDist(US_FRONT, f, sizeof f); fmtDist(US_LEFT, l, sizeof l);
  fmtDist(US_RIGHT, r, sizeof r); fmtDist(US_REAR, b, sizeof b);
  Serial.printf("[%-8s|%s|%-11s] F:%-5s L:%-5s R:%-5s B:%-5s | IR L:%s R:%s | FLAME %s | LDR %4u %3u%% "
                "| HDG %3.0f | lane %u dir %c blk %u | mot %d/%d fan %s | loop %luus\n",
                SYS_NAMES[sysState], nav.mode == MODE_ZIGZAG ? "ZZ" : "BN",
                sysState == SYS_RUNNING ? NAV_NAMES[nav.state] : "-",
                f, l, r, b, irOff[0] ? "AIR" : "flr", irOff[1] ? "AIR" : "flr",
                !FLAME_ENABLED ? "off" : (fireActive ? "FIRE" : "ok"),
                (unsigned)getLightRaw(), (unsigned)getLightPercent(), nav.heading,
                (unsigned)nav.laneCount, nav.turnDir > 0 ? 'R' : 'L', (unsigned)nav.blockedEvents,
                motorCur[0], motorCur[1], fanOn ? "ON" : "off", (unsigned long)loopMaxUs);
}

void printStatus() {
  const uint32_t now = millis();
  if (now - lastStatusMs < STATUS_INTERVAL_MS) return;
  lastStatusMs = now;
  printStatusLine();
  loopMaxUs = 0;
}

void printDetails() {
  printStatusLine();
  for (uint8_t i = 0; i < US_COUNT; i++)
    Serial.printf("  US %-5s fails: %lu total, %u in a row%s\n", us[i].name, (unsigned long)us[i].totalFails,
                  (unsigned)us[i].fails, usValid((UsIndex)i) ? "" : "  [not valid]");
  Serial.printf("  IR floor L:%s R:%s | lifts %lu | fire events %lu | obstacles %lu | lanes %u | edges %u\n",
                irFloorLevel[0] == HIGH ? "HIGH" : "LOW", irFloorLevel[1] == HIGH ? "HIGH" : "LOW",
                (unsigned long)liftCount, (unsigned long)fireEvents, (unsigned long)nav.obstacleEvents,
                (unsigned)nav.laneCount, (unsigned)nav.edgeTurns);
  printCalibration();
}

void printHelp() {
  Serial.println(F(
    "\n---------------- COMMANDS (115200, Newline) ----------------\n"
    " p          pause / resume            m   mode ZIGZAG <-> BOUNCE\n"
    " s          detailed status           v   verbose navigation log\n"
    " x          reset a latched fire alarm\n"
    " z          restart the zigzag pattern (first shift = START_TURN_DIR)\n"
    " Tests (pause first):\n"
    " f [cm]     forward, default 3        b [cm]  backward, default 3\n"
    " c [ms]     straight run, default 2000 (for mspcm and trim)\n"
    " l [deg]    pivot left, default 90    r [deg] pivot right, default 90\n"
    " u          180 turn                  i       re-learn IR floor level\n"
    " t          wheel test: each wheel forward + back, one at a time\n"
    " + / -      right wheel power +/- 2 %  (then  save)\n"
    " set speed <90-255>  forward speed (then  save)\n"
    " Calibration:  cal   save   defaults\n"
    " set mspcm|degl|degr|mcomp|tcomp|triml|trimr|lane|minl|minr <value>\n"
    " Console: manual  auto  zigzag  bounce  pause  resume  stop  fan 0|1\n"
    "-------------------------------------------------------------"));
}

bool testsAllowed() {
  if (sysState != SYS_PAUSED && sysState != SYS_MANUAL) { Serial.println(F("[CMD] Pause first with  p")); return false; }
  if (isMoving())             { Serial.println(F("[CMD] Wait for the current move to finish")); return false; }
  return true;
}

void setParam(const char* key, const char* valStr) {
  if (!key || !valStr) { Serial.println(F("[CMD] usage: set <name> <value>")); return; }
  const float v = atof(valStr);
  bool ok = true;
  if      (!strcmp(key, "mspcm") && v > 1 && v < 500)       cal.msPerCm = v;
  else if (!strcmp(key, "degl")  && v > 0.5f && v < 50)      cal.msPerDegLeft = v;
  else if (!strcmp(key, "degr")  && v > 0.5f && v < 50)      cal.msPerDegRight = v;
  else if (!strcmp(key, "mcomp") && v >= 0 && v < 1000)      cal.moveCompMs = (uint16_t)v;
  else if (!strcmp(key, "tcomp") && v >= 0 && v < 1000)      cal.turnCompMs = (uint16_t)v;
  else if (!strcmp(key, "triml") && v >= 0.5f && v <= 1.5f)  cal.trimLeft = v;
  else if (!strcmp(key, "trimr") && v >= 0.5f && v <= 1.5f)  cal.trimRight = v;
  else if (!strcmp(key, "lane")  && v >= 5 && v <= 60)       cal.laneCm = v;
  else if (!strcmp(key, "minl")  && v >= 0 && v <= 200)      cal.minLeft = (uint8_t)v;
  else if (!strcmp(key, "minr")  && v >= 0 && v <= 200)      cal.minRight = (uint8_t)v;
  else if (!strcmp(key, "speed") && v >= 90 && v <= 255)     cal.fwdPwm = (uint8_t)v;
  else ok = false;
  if (ok) { printCalibration(); Serial.println(F("[CAL] Not saved yet - type  save")); }
  else Serial.println(F("[CMD] Unknown name or value out of range"));
}

void executeCommand(char* line) {
  for (char* p = line; *p; ++p) *p = (char)tolower((unsigned char)*p);
  char* cmd = strtok(line, " ");
  char* a1 = strtok(nullptr, " ");
  char* a2 = strtok(nullptr, " ");
  if (!cmd) return;

  if (!strcmp(cmd, "h") || !strcmp(cmd, "help")) { printHelp(); return; }
  if (!strcmp(cmd, "p")) { userPaused = !userPaused; Serial.println(userPaused ? F("[CMD] Paused") : F("[CMD] Resuming")); return; }
  if (!strcmp(cmd, "s")) { printDetails(); return; }
  if (!strcmp(cmd, "v")) { verbose = !verbose; Serial.printf("[CMD] Verbose %s\n", verbose ? "ON" : "off"); return; }
  if (!strcmp(cmd, "m")) {
    nav.mode = nav.mode == MODE_ZIGZAG ? MODE_BOUNCE : MODE_ZIGZAG;
    Serial.printf("[CMD] Mode: %s\n", nav.mode == MODE_ZIGZAG ? "ZIGZAG" : "BOUNCE");
    if (sysState == SYS_RUNNING) navReset();
    return;
  }
  if (!strcmp(cmd, "z")) { zigzagReset(); Serial.println(F("[CMD] Zigzag pattern restarted")); return; }
  // console / long-form commands
  if (!strcmp(cmd, "manual")) { stopMotors(); manualMode = true; manualFan = false; Serial.println(F("[CMD] Manual mode")); return; }
  if (!strcmp(cmd, "auto"))   { stopMotors(); manualMode = false; manualFan = false; Serial.println(F("[CMD] Auto mode")); return; }
  if (!strcmp(cmd, "zigzag") || !strcmp(cmd, "bounce")) {
    nav.mode = !strcmp(cmd, "zigzag") ? MODE_ZIGZAG : MODE_BOUNCE;
    Serial.printf("[CMD] Mode: %s\n", nav.mode == MODE_ZIGZAG ? "ZIGZAG" : "BOUNCE");
    if (sysState == SYS_RUNNING) navReset();
    return;
  }
  if (!strcmp(cmd, "pause"))  { userPaused = true;  Serial.println(F("[CMD] Paused")); return; }
  if (!strcmp(cmd, "resume")) { userPaused = false; Serial.println(F("[CMD] Resuming")); return; }
  if (!strcmp(cmd, "stop")) {
    motorTestStep = 0;
    stopMotors();
    if (!manualMode) userPaused = true;
    Serial.println(F("[CMD] STOP"));
    return;
  }
  if (!strcmp(cmd, "fan")) {
    if (sysState != SYS_MANUAL) { Serial.println(F("[CMD] Fan control only in manual mode")); return; }
    manualFan = a1 && atoi(a1) != 0;
    setFan(manualFan);
    return;
  }
  if (!strcmp(cmd, "cal")) { printCalibration(); return; }
  if (!strcmp(cmd, "save")) { saveCalibration(); return; }
  if (!strcmp(cmd, "defaults")) { loadCalibrationDefaults(); printCalibration(); Serial.println(F("[CAL] Defaults loaded - type  save  to keep")); return; }
  if (!strcmp(cmd, "set")) { setParam(a1, a2); return; }
  if (!strcmp(cmd, "+") || !strcmp(cmd, "-")) {          // right wheel power +/- 2 %
    cal.trimRight = constrain(cal.trimRight + (cmd[0] == '+' ? 0.02f : -0.02f), 0.5f, 1.5f);
    Serial.printf("[TRIM] right = %.2f  left = %.2f  (type  save  to keep it)\n", cal.trimRight, cal.trimLeft);
    return;
  }
  if (!strcmp(cmd, "x")) {
    if (!fireActive) Serial.println(F("[CMD] No fire alarm active"));
    else if (flameRaw[0] || flameRaw[1]) Serial.println(F("[CMD] Flame still detected - cannot reset"));
    else { fireActive = false; Serial.println(F("[FIRE] Alarm reset by user")); }
    return;
  }

  const bool isTest = !strcmp(cmd, "f") || !strcmp(cmd, "b") || !strcmp(cmd, "c") || !strcmp(cmd, "l") ||
                      !strcmp(cmd, "r") || !strcmp(cmd, "u") || !strcmp(cmd, "i") || !strcmp(cmd, "t");
  if (!isTest) { Serial.println(F("[CMD] Unknown command - type h")); return; }
  if (!testsAllowed()) return;
  if (!strcmp(cmd, "i")) { stopMotors(); calibrateIrSensors(); return; }
  if (!strcmp(cmd, "t")) { startMotorTest(); return; }

  const float v = a1 ? atof(a1) : 0.0f;
  bool started = false;
  uint32_t ms = 0;
  if (!strcmp(cmd, "f")) {
    const float cm = v > 0 ? v : 3.0f; ms = msForDistance(cm); started = moveForwardDistance(cm);
    Serial.printf("[TEST] Forward %.1f cm (%lu ms)\n", cm, (unsigned long)ms);
  } else if (!strcmp(cmd, "b")) {
    const float cm = v > 0 ? v : 3.0f; ms = msForDistance(cm); started = moveBackwardDistance(cm);
    Serial.printf("[TEST] Backward %.1f cm (%lu ms)\n", cm, (unsigned long)ms);
  } else if (!strcmp(cmd, "c")) {
    ms = v > 0 ? (uint32_t)v : CAL_RUN_MS; started = startTimed(MOTION_FORWARD, MANEUVER_PWM, ms);
    Serial.printf("[TEST] Straight run %lu ms. Measure D cm, then: set mspcm %lu/D\n",
                  (unsigned long)ms, (unsigned long)(ms > cal.moveCompMs ? ms - cal.moveCompMs : ms));
  } else if (!strcmp(cmd, "l")) {
    const float d = v > 0 ? v : 90.0f; ms = msForTurn(d, true); started = turnLeft(d);
    Serial.printf("[TEST] Left %.0f deg (%lu ms)\n", d, (unsigned long)ms);
  } else if (!strcmp(cmd, "r")) {
    const float d = v > 0 ? v : 90.0f; ms = msForTurn(d, false); started = turnRight(d);
    Serial.printf("[TEST] Right %.0f deg (%lu ms)\n", d, (unsigned long)ms);
  } else if (!strcmp(cmd, "u")) {
    ms = msForTurn(180, true); started = turnLeft(180);
    Serial.printf("[TEST] 180 turn (%lu ms)\n", (unsigned long)ms);
  }
  if (!started) Serial.println(F("[TEST] Not started - motors inhibited (lifted or fire)"));
}

void handleSerialCommands() {
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      cmdBuf[cmdLen] = '\0';
      if (cmdLen > 0) executeCommand(cmdBuf);
      cmdLen = 0;
    } else if (cmdLen < sizeof(cmdBuf) - 1) {
      cmdBuf[cmdLen++] = c;
    }
  }
}

// ============================================================================
// 15) STATUS LED (GPIO 2)
// ============================================================================
void updateStatusLed() {
  uint16_t period = 1000, onTime = 100;
  switch (sysState) {
    case SYS_BOOT:         period = 400;  onTime = 200;  break;
    case SYS_RUNNING:      period = 1000; onTime = 100;  break;
    case SYS_PAUSED:       period = 2000; onTime = 1000; break;
    case SYS_LIFTED:       period = 200;  onTime = 100;  break;
    case SYS_FIRE:         period = 1;    onTime = 1;    break;
    case SYS_SENSOR_FAULT: period = 600;  onTime = 300;  break;
    case SYS_MANUAL:       period = 500;  onTime = 50;   break;
  }
  digitalWrite(PIN_STATUS_LED, (sysState == SYS_FIRE || millis() % period < onTime) ? HIGH : LOW);
}

// ============================================================================
// 16) WI-FI CONSOLE  (web task on core 0, talks to the main loop through a
//     snapshot (read-only) and a command queue (write) — never shared motors)
// ============================================================================
struct Snapshot {
  uint32_t t;
  uint8_t sys, navState, navMode;
  bool paused;
  float us[US_COUNT];
  bool usOk[US_COUNT];
  bool irFloorL, irFloorR, lifted;
  uint16_t irFlips;
  bool flameEn, flameNow, fireActive;
  uint16_t ldrRaw;
  uint8_t ldrPct;
  int16_t lc, rc, lt, rt;
  bool kickL, kickR, fan;
  Calibration cal;
  uint8_t blk;
  uint16_t lane, edges;
  int8_t dir;
  float hdg;
  uint32_t loopUs;
};
Snapshot snap;
portMUX_TYPE snapMux = portMUX_INITIALIZER_UNLOCKED;
uint32_t lastSnapMs = 0;
uint32_t loopMaxWindowUs = 0;

enum WebCmdType : uint8_t { WC_MOTOR, WC_LINE };
struct WebCmd { WebCmdType type; int16_t a, b; char text[40]; };
QueueHandle_t webQueue = nullptr;
WebServer server(80);
int16_t manualL = 0, manualR = 0;

void updateSnapshot() {
  const uint32_t now = millis();
  if (now - lastSnapMs < SNAPSHOT_MS) return;
  lastSnapMs = now;
  Snapshot s;
  s.t = now;
  s.sys = sysState; s.navState = nav.state; s.navMode = nav.mode; s.paused = userPaused;
  for (uint8_t i = 0; i < US_COUNT; i++) { s.usOk[i] = usValid((UsIndex)i); s.us[i] = s.usOk[i] ? us[i].filtered : 0.0f; }
  s.irFloorL = !irOff[0]; s.irFloorR = !irOff[1]; s.lifted = groundState != GROUND_ON_FLOOR;
  s.irFlips = irFlipsPerSec;
  s.flameEn = FLAME_ENABLED; s.flameNow = flameRaw[0] || flameRaw[1]; s.fireActive = fireActive;
  s.ldrRaw = ldrRaw; s.ldrPct = ldrPercent;
  s.lc = motorCur[0]; s.rc = motorCur[1]; s.lt = motorTarget[0]; s.rt = motorTarget[1];
  s.kickL = (int32_t)(kickUntilMs[0] - now) > 0; s.kickR = (int32_t)(kickUntilMs[1] - now) > 0;
  s.fan = fanOn;
  s.cal = cal;
  s.blk = nav.blockedEvents; s.lane = nav.laneCount; s.edges = nav.edgeTurns; s.dir = nav.turnDir; s.hdg = nav.heading;
  s.loopUs = loopMaxWindowUs;
  loopMaxWindowUs = 0;
  portENTER_CRITICAL(&snapMux);
  snap = s;
  portEXIT_CRITICAL(&snapMux);
}

void queueLine(const char* line) {
  if (!webQueue) return;
  WebCmd c;
  c.type = WC_LINE; c.a = c.b = 0;
  strncpy(c.text, line, sizeof(c.text) - 1);
  c.text[sizeof(c.text) - 1] = '\0';
  xQueueSend(webQueue, &c, 0);
}

void sendJson(const char* body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", body);
}

void handleStatus() {
  lastClientMs = millis();
  Snapshot s;
  portENTER_CRITICAL(&snapMux);
  s = snap;
  portEXIT_CRITICAL(&snapMux);
  const bool manual = s.sys == SYS_MANUAL;
  static char buf[1200];
  snprintf(buf, sizeof buf,
    "{\"t\":%lu,\"state\":\"%s\",\"mode\":\"%s\",\"paused\":%d,"
    "\"nav\":{\"mode\":\"%s\",\"st\":\"%s\",\"blk\":%u,\"lane\":%u,\"edges\":%u,\"turnDir\":%d,\"hdg\":%.0f},"
    "\"us\":[%.1f,%.1f,%.1f,%.1f],\"usValid\":[%d,%d,%d,%d],"
    "\"ir\":{\"l\":%d,\"r\":%d,\"lift\":%d,\"gl\":%u,\"armed\":1},"
    "\"flame\":{\"en\":%d,\"now\":%d,\"active\":%d,\"latched\":%d},"
    "\"ldr\":{\"raw\":%u,\"pct\":%u},"
    "\"mot\":{\"lc\":%d,\"rc\":%d,\"lt\":%d,\"rt\":%d,\"kl\":%d,\"kr\":%d},\"fan\":%d,"
    "\"cal\":{\"lmin\":%u,\"rmin\":%u,\"ltrim\":%.2f,\"rtrim\":%.2f,\"mspcm\":%.2f,\"degl\":%.2f,\"degr\":%.2f,"
    "\"mcomp\":%u,\"tcomp\":%u,\"lane\":%.1f},"
    "\"batt\":{\"en\":0},\"loop\":%lu}",
    (unsigned long)s.t, SYS_NAMES[s.sys], manual ? "manual" : "auto", s.paused ? 1 : 0,
    s.navMode == MODE_ZIGZAG ? "zigzag" : "bounce", NAV_NAMES[s.navState],
    (unsigned)s.blk, (unsigned)s.lane, (unsigned)s.edges, (int)s.dir, s.hdg,
    s.us[0], s.us[1], s.us[2], s.us[3], s.usOk[0], s.usOk[1], s.usOk[2], s.usOk[3],
    s.irFloorL, s.irFloorR, s.lifted, (unsigned)s.irFlips,
    s.flameEn, s.flameNow, s.fireActive, (s.fireActive && FIRE_LATCH) ? 1 : 0,
    (unsigned)s.ldrRaw, (unsigned)s.ldrPct,
    s.lc, s.rc, s.lt, s.rt, s.kickL, s.kickR, s.fan,
    (unsigned)s.cal.minLeft, (unsigned)s.cal.minRight, s.cal.trimLeft, s.cal.trimRight, s.cal.msPerCm,
    s.cal.msPerDegLeft, s.cal.msPerDegRight, (unsigned)s.cal.moveCompMs, (unsigned)s.cal.turnCompMs, s.cal.laneCm,
    (unsigned long)s.loopUs);
  sendJson(buf);
}

void handleMotor() {
  lastClientMs = millis();
  WebCmd c;
  c.type = WC_MOTOR;
  c.a = (int16_t)constrain(server.arg("l").toInt(), -255L, 255L);
  c.b = (int16_t)constrain(server.arg("r").toInt(), -255L, 255L);
  c.text[0] = '\0';
  if (webQueue) xQueueSend(webQueue, &c, 0);
  sendJson("{\"ok\":1}");
}

void handleMode() {   // m = auto | manual | zigzag | bounce | pause | resume
  lastClientMs = millis();
  const String m = server.arg("m");
  if (m == "auto" || m == "manual" || m == "zigzag" || m == "bounce" || m == "pause" || m == "resume") queueLine(m.c_str());
  sendJson("{\"ok\":1}");
}

void handleFan() {
  lastClientMs = millis();
  queueLine(server.arg("on").toInt() ? "fan 1" : "fan 0");
  sendJson("{\"ok\":1}");
}

void handleCal() {    // any of: lmin rmin ltrim rtrim mspcm degl degr mcomp tcomp lane, save=1
  lastClientMs = millis();
  const char* keys[][2] = {{"lmin", "minl"}, {"rmin", "minr"}, {"ltrim", "triml"}, {"rtrim", "trimr"},
                          {"mspcm", "mspcm"}, {"degl", "degl"}, {"degr", "degr"},
                          {"mcomp", "mcomp"}, {"tcomp", "tcomp"}, {"lane", "lane"}};
  char line[40];
  for (auto& k : keys) {
    if (!server.hasArg(k[0])) continue;
    snprintf(line, sizeof line, "set %s %.3f", k[1], server.arg(k[0]).toFloat());
    queueLine(line);
  }
  if (server.arg("save") == "1") queueLine("save");
  sendJson("{\"ok\":1}");
}

void handleCmd() {    // any serial command line, e.g. c=l%20360  or  c=x
  lastClientMs = millis();
  const String c = server.arg("c");
  if (c.length() > 0 && c.length() < 40) queueLine(c.c_str());
  sendJson("{\"ok\":1}");
}

void handleRoot() {
  lastClientMs = millis();
  server.send_P(200, "text/html", DASHBOARD_HTML);
}

void webTask(void*) {
  for (;;) {
    server.handleClient();
    vTaskDelay(2);
  }
}

void setupWifi() {
  if (!WIFI_ENABLED) return;
  webQueue = xQueueCreate(16, sizeof(WebCmd));
  WiFi.mode(WIFI_AP);
  const bool apOk = WiFi.softAP(AP_SSID, AP_PASS);
  if (WIFI_LOW_TX_POWER) WiFi.setTxPower(WIFI_POWER_8_5dBm);   // plenty for one room, much lower current peaks
  if (!apOk) {
    Serial.println(F("[WIFI] ERROR: hotspot failed to start (password must be 8+ characters)"));
    return;
  }
  server.on("/", handleRoot);
  server.on("/api/status", handleStatus);
  server.on("/api/motor", handleMotor);
  server.on("/api/mode", handleMode);
  server.on("/api/fan", handleFan);
  server.on("/api/cal", handleCal);
  server.on("/api/cmd", handleCmd);
  server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
  server.begin();
  xTaskCreatePinnedToCore(webTask, "web", 6144, nullptr, 1, nullptr, 0);
  Serial.printf("[WIFI] Hotspot \"%s\" (password %s) -> open http://%s\n",
                AP_SSID, AP_PASS, WiFi.softAPIP().toString().c_str());
}

// Runs on core 1 inside loop(): applies what the console asked for.
void processWebCommands() {
  if (!webQueue) return;
  WebCmd c;
  while (xQueueReceive(webQueue, &c, 0) == pdTRUE) {
    if (c.type == WC_MOTOR) {
      if (sysState == SYS_MANUAL) {
        manualL = c.a; manualR = c.b;
        if (!isMoving()) manualDrive(c.a, c.b);   // a running calibration test finishes first
      }
    } else {
      executeCommand(c.text);
    }
  }
  // Manual drive stops if the console goes quiet (phone locked, Wi-Fi lost)
  if (sysState == SYS_MANUAL && motion.type == MOTION_DRIVE && !motorTestStep &&
      millis() - lastClientMs > MANUAL_WATCHDOG_MS) {
    stopMotors();
    manualL = manualR = 0;
    Serial.println(F("[WIFI] Console silent - manual drive stopped"));
  }
}

// ============================================================================
// 17) SETUP & LOOP
// ============================================================================
void setup() {
  loadCalibrationDefaults();                 // trims needed before the first motor write
  pwmBegin(PIN_IN1, CH_IN1, PWM_FREQ_HZ);    // motor outputs to a safe state first
  pwmBegin(PIN_IN2, CH_IN2, PWM_FREQ_HZ);
  pwmBegin(PIN_IN3, CH_IN3, PWM_FREQ_HZ);
  pwmBegin(PIN_IN4, CH_IN4, PWM_FREQ_HZ);
  motorHardStop();
  pwmBegin(PIN_FAN, CH_FAN, FAN_PWM_FREQ_HZ);
  pwmOut(PIN_FAN, CH_FAN, 0);
  pinMode(PIN_STATUS_LED, OUTPUT);

  Serial.begin(SERIAL_BAUD);
  Serial.println(F("\n==================================================="));
  Serial.println(F("  ESP32 Robot Vacuum - firmware v2.4 (bounce + zigzag + Wi-Fi console)"));
  Serial.println(F("==================================================="));
  const esp_reset_reason_t rr = esp_reset_reason();
  Serial.printf("[BOOT] Reset reason: %d%s\n", (int)rr,
                rr == ESP_RST_BROWNOUT ? "  <-- BROWNOUT: the 5 V supply dipped (Wi-Fi/motors). Use a separate 5 V buck + 470-1000 uF"
                : rr == ESP_RST_POWERON ? " (power-on)" : rr == ESP_RST_SW ? " (software)" : rr == ESP_RST_PANIC ? "  <-- CRASH" : "");
  Serial.printf("[BOOT] Motors: LEFT wheel = %s, RIGHT wheel = %s (ENA+ENB jumpers ON)\n",
                MOTORS_SWAPPED ? "IN3/IN4 (27/14)" : "IN1/IN2 (25/26)", MOTORS_SWAPPED ? "IN1/IN2 (25/26)" : "IN3/IN4 (27/14)");
  Serial.println(F("[BOOT]       US trig/echo F 4/36  L 16/35  R 17/34  B 23/39 | IR 13,18 | flame 19,32 | LDR 33 | fan 21"));

  loadCalibration();
  printCalibration();

  pinMode(PIN_IR_LEFT, INPUT);
  pinMode(PIN_IR_RIGHT, INPUT);
  if (!LIFT_ENABLED) Serial.println(F("[WARN] Lift detection DISABLED - the motors keep running when lifted!"));
  if (FLAME_ENABLED) {
    pinMode(PIN_FLAME_1, FLAME_USE_PULLUP ? INPUT_PULLUP : INPUT);
    pinMode(PIN_FLAME_2, FLAME_USE_PULLUP ? INPUT_PULLUP : INPUT);
  } else {
    Serial.println(F("[WARN] Flame sensors DISABLED - no fire protection!"));
  }
  analogReadResolution(12);
  setupUltrasonics();
  calibrateIrSensors();
  setupWifi();

  nav.mode = DEFAULT_MODE;
  nav.heading = 0.0f;
  nav.lastTurn = ACT_NONE;
  zigzagReset();
  navReset();
  userPaused = START_PAUSED;
  bootReadyMs = millis() + START_DELAY_MS;
  Serial.printf("[SYS] Mode %s. Starting in %u ms - place the robot in a room corner, facing along a wall.\n",
                nav.mode == MODE_ZIGZAG ? "ZIGZAG" : "BOUNCE", (unsigned)START_DELAY_MS);
  Serial.println(F("[SYS] Type  p  to pause,  h  for help."));
}

void loop() {
  const uint32_t t0 = micros();

  checkGroundSafety();       // 1. lift - highest priority
  checkFlameSensors();       // 2. fire
  readUltrasonicSensors();   // 3. distances (non-blocking)
  readLightSensor();         // 4. LDR, only between pings
  handleSerialCommands();
  processWebCommands();      // console requests (queued from core 0)
  updateMotorTest();
  updateSystemState();
  if (sysState == SYS_RUNNING) autonomousNavigation();
  updateMotion();            // timed moves + soft-start ramp
  updateStatusLed();
  updateSnapshot();
  printStatus();

  const uint32_t dt = micros() - t0;
  if (dt > loopMaxUs) loopMaxUs = dt;
  if (dt > loopMaxWindowUs) loopMaxWindowUs = dt;
}
