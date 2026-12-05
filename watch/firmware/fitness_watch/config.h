#pragma once
/*
 * config.h — hardware configuration for the FitnessAI Watch.
 *
 * Scope right now: SCREEN + heart-rate/SpO2 + accel/gyro (Milestone 3).
 * Edit these to match your wiring, then flash. (GPS, battery, buttons,
 * Wi-Fi come in later milestones.)
 *
 * Board: ESP32-C3 SuperMini. I2C idles HIGH, so GPIO 8 (a strapping pin) is
 * safe for the bus. Set a pin to -1 to disable.
 */

#include <stdint.h>   // uint32_t, used by the shared types at the bottom

// ── Board ────────────────────────────────────────────────────────────────────
#define BOARD_NAME      "ESP32-C3 SuperMini"
#define DEVICE_NAME     "fitness_watch"

// ── I2C bus (display + MAX30105 + MPU6050 all share this one bus) ───────────
// VERIFIED ON HARDWARE (i2c_scan/general_scan with phantom rejection): the
// MPU6050 answers at 0x68 on SDA=GPIO 7, SCL=GPIO 8. The LCD1602 did NOT answer
// anywhere — the earlier 0x27 reading at 0/2 was a floating-line phantom. An
// unpowered backpack is invisible on I2C, and a 5 V module fed 3V3 is
// effectively unpowered, so read the LCD wiring note below before re-scanning.
// If the LCD is to join this bus it must be on THESE same pins.
// Set a pin to -1 to disable.
#define PIN_I2C_SDA     7               // data
#define PIN_I2C_SCL     8               // clock
#define I2C_CLOCK_HZ    100000          // 100 kHz standard-mode. 400 kHz fast-mode
                                        // corrupts this board's marginal bus (blank
                                        // OLED, MAX30105 fails). Do not raise.

// ── Known I2C addresses (for the bus scanner) ────────────────────────────────
// The boot scanner labels every device that answers, whichever panel happens to
// be configured, so these are bus facts rather than panel settings and live
// here rather than in a display module.
#define I2C_ADDR_SSD1306      0x3C
#define I2C_ADDR_SSD1306_ALT  0x3D

// ── Display module ───────────────────────────────────────────────────────────
// Which physical panel is fitted. Everything specific to a panel -- geometry,
// I2C address, init quirks, wiring -- lives in its own directory under
// ../displays/, one per module. Change the ONE line below and rebuild.
//
//   DISPLAY_SSD1306_OLED    0.96" SSD1306 128x64 OLED, I2C 0x3C, 3V3
//                           ../displays/ssd1306_oled/
//   DISPLAY_HD44780_1602    16x2 character LCD + PCF8574 backpack, 5V
//                           ../displays/hd44780_1602/
//   DISPLAY_HD44780_2004A   20x4 character LCD + PCF8574 backpack, 5V
//                           ../displays/hd44780_2004a/   <-- current
//
// The two HD44780 panels share one driver: every LCD screen has a two-row and a
// four-row layout and picks between them on LCD_ROWS, so they differ only in
// geometry. They stay separate directories because the wiring, verified
// addresses and gotchas differ per module -- see ../displays/README.md.
#define DISPLAY_SSD1306_OLED    0
#define DISPLAY_HD44780_1602    1
#define DISPLAY_HD44780_2004A   2

// Overridable from the build (-DDISPLAY_MODULE=...) so CI can compile every
// panel from the one source tree; the default below is what a plain build uses.
#ifndef DISPLAY_MODULE
#define DISPLAY_MODULE          DISPLAY_HD44780_2004A
#endif

// Driver selector used by the ~40 #if blocks in the sketch. Set by the panel
// config included below -- do not set it by hand.
#define DISPLAY_OLED      0
#define DISPLAY_LCD1602   1

#if   DISPLAY_MODULE == DISPLAY_SSD1306_OLED
  #include "../displays/ssd1306_oled/display_config.h"
#elif DISPLAY_MODULE == DISPLAY_HD44780_1602
  #include "../displays/hd44780_1602/display_config.h"
#elif DISPLAY_MODULE == DISPLAY_HD44780_2004A
  #include "../displays/hd44780_2004a/display_config.h"
#else
  #error "DISPLAY_MODULE is not set to a known panel - see ../displays/"
#endif

// ── Demo mode ────────────────────────────────────────────────────────────────
// 1 = STANDALONE DEMO UNIT. The watch runs completely offline: no BLE, no WiFi,
// no SoftAP setup portal, no NTP, no cloud sync, and no pairing screen. Nothing
// is transmitted and nothing needs to be paired -- power it on and it shows the
// clock and heart rate. The screen rotation is trimmed to those two.
//
// Set to 0 for the full product firmware (BLE pairing + /ingest sync).
#define DEMO_MODE       1

// DEMO_MODE only. With no MAX30105 fitted there is no pulse to read, so the HR
// screen would sit at "--" forever. 1 = put a gently drifting resting rate on
// screen instead, so a demo unit has something to show.
//
// It is labelled "demo" on every screen that displays it and in the serial log,
// and DEMO_MODE transmits nothing, so it cannot be mistaken for a measurement
// or leak into the backend. Set to 0 to show "--" when the sensor is absent.
// A real MAX30105, if fitted, always takes precedence over this.
#define DEMO_HR_SYNTH   0

// DEMO_MODE only. A demo unit has no buttons wired, so nothing would ever
// advance the screen off HOME. Cycle through the rotation on a timer instead.
// 0 disables auto-advance (useful if you HAVE wired the buttons).
#define DEMO_SCREEN_MS  5000

// DIAGNOSTIC — 1 = run with the RADIO COMPLETELY OFF (no BLE, no WiFi AP/portal,
// no NTP) and force the home screen. Use to isolate the display "tweaking":
// still corrupt with this on = electrical/bus/drawing issue; clean = the radio
// preempting the ~82 ms frame write is the corruption source. Set back to 0 for
// normal operation.
#define DISPLAY_RADIO_TEST      0

// ── Heart rate / SpO2 (MAX30105, SparkFun MAX3010x library) ──────────────────
// INT pin is unwired (polling only) — leave at -1.
#define MAX30105_ADDR   0x57
#define PIN_MAX30105_INT (-1)

// ── Accelerometer / gyro (MPU6050, Adafruit_MPU6050 library) ─────────────────
// AD0 is tied low on the breakout (or floating with its onboard pulldown) ->
// default address 0x68. INT pin is unwired (polling only) — leave at -1.
#define MPU6050_ADDR    0x68
#define PIN_MPU6050_INT (-1)

// ── Buttons (tactile) ────────────────────────────────────────────────────────
// Button A = Back / previous screen (hold = home). Button B = single-press home /
// double-press display mute (vitals keep running). Both are non-strapping GPIOs,
// so holding them at reset is safe.
#define PIN_BTN_A       4
#define PIN_BTN_B       5

// Legacy B hold-to-standby window — no longer used by the sketch (the double
// tap replaced it). Kept only for reference / config-hygiene checks.
#define BTN_STANDBY_HOLD_MS  1500

// Double-tap window for button B (GPIO5): two presses inside this time = the
// display-only screen-off toggle. Vitals (HR sampling, steps, BLE/WiFi) keep
// running — this is display mute, not sleep. Same double press wakes it back.
//
// RAISED FROM 400 ms after simulator testing showed the gesture was
// UNREACHABLE at 400: no press width worked (100/150/200/250/300 ms all failed).
// A full 128x64 frame at 100 kHz blocks loop() for ~90 ms every 200 ms, so a
// press has to be long (>=250 ms) just to be observed, while its release can
// then be confirmed up to ~140 ms late (debounce + one blind window). Two taps
// could not fit in 400 ms. See lab-notes/2026-08-12-findings.md.
//
// NOT YET VERIFIED ON HARDWARE OR IN THE SIM — Smart App Control is currently
// blocking the RISC-V compiler, so this value has not been rebuilt and re-run.
#define BTN_DOUBLE_TAP_MS    700

// Wiring polarity. The firmware reads "pressed" on either edge — pick the one
// that matches how the buttons are physically wired:
//   BTN_ACTIVE_HIGH  0 = button throws the pin LOW (GPIO→button→GND rail; the
//                        classic INPUT_PULLUP build). This is the README default.
//   BTN_ACTIVE_HIGH  1 = button throws the pin HIGH (GPIO→330R→button→3.3V rail);
//                        the pin then uses INPUT_PULLDOWN so it sits LOW until
//                        the button is pressed.
#define BTN_ACTIVE_HIGH  1

// ── Standby / display-off (battery saving) ───────────────────────────────────
// Hold button B (GPIO5) for BTN_HOLD_MS to put the watch to sleep: the OLED is
// powered down, the sensors stop being polled, and the CPU enters light sleep.
// A quick press of button B wakes it back up.

// Button B is the perf/confirm button. In the default layout that is GPIO 5.
#define PIN_SLEEP_BTN   PIN_BTN_B

// ── Battery monitor (M7) ─────────────────────────────────────────────────────
// Wiring:  OUT+ ──[100k]──┬──> PIN_BATT_ADC        (+ 100nF from that pin to GND)
//                         └──[100k]── GND
// Tap the charger's OUT+, not BAT+, so the divider stops drawing if protection trips.
// The divider halves the cell so a full 4.2 V lands at 2.1 V, inside ADC1's
// 11 dB range. 2x100k draws only 21 uA, so it can stay connected permanently.
// MUST be an ADC1 pin (GPIO 0-4) — ADC2 stops working the moment WiFi is on.
// DEFAULTS TO -1 (disabled) because the divider is not built yet — an unwired
// ADC pin floats and would report a random percentage. Change this to 3 the
// moment the two 100k resistors are soldered on. See POWER.md.
#define PIN_BATT_ADC        (-1)
#define BATT_DIVIDER_RATIO  2.0f    // (R_top + R_bot) / R_bot  -> 100k/100k = 2.0
#define BATT_CAL_SCALE      1.00f   // trim: measured_by_multimeter / reported_by_watch

// Optional TRUE USB detection: a second divider off the CHARGER's USB input.
//   VBUS_CHG ──[100k]──┬──> PIN_USB_SENSE   └──[100k]── GND   (5.0 V -> 2.5 V)
// Tap VBUS_CHG, NOT the board's 5V pin. On the 5V pin it reads 2.50 V with a
// cable and 2.38 V on battery (4.75 V through D1) — 120 mV apart, inside the
// C3 ADC's own error. From VBUS_CHG it is 2.50 V vs 0 V.
// Without it the firmware guesses from cell voltage alone, which cannot tell a
// just-charged cell from an actively powered one. -1 = not wired.
#define PIN_USB_SENSE       (-1)    // GPIO 1 on the Rev B sheet (free ADC1 pin)
#define USB_DIVIDER_RATIO   2.0f
#define USB_PRESENT_MV      4000    // 5V rail this high = USB really is plugged in

// Optional exact charge state, from the TP4056's CHRG LED pad through its own
// 100k/100k divider (R9/R10, marked DNP on the sheet). Do NOT wire the pad
// straight to a GPIO: when the charger is idle that node floats up toward 5 V
// through the LED, past the C3's 3.6 V absolute max. Low = charging.
// Without it, USB_SENSE plus a rising cell voltage is a good enough guess.
#define PIN_CHG_STAT        (-1)    // GPIO 0 on the Rev B sheet

#define BATT_SAMPLES        16      // ADC reads averaged per measurement (C3 ADC is noisy)
#define BATT_INTERVAL_MS    10000   // re-measure this often
#define BATT_FULL_MV        4200    // a Li-ion cell at 100%
#define BATT_LOW_MV         3500    // show "LOW" below this
#define BATT_CRIT_MV        3400    // below this, shed load (radio off) to protect the cell
#define BATT_USB_MV         4250    // fallback USB guess: a resting cell can't exceed 4.2 V

// ── Power optimisation (M8) ──────────────────────────────────────────────────
// Measured baseline before these: ~48 mA unpaired, and roughly DOUBLE that once
// WiFi associates, because the radio was pinned awake. On a 500 mAh cell that
// was ~10 h idle and ~4 h paired. See lab-notes/ and POWER.md.

// CPU clock. 80 MHz is the lowest the WiFi radio will run at, and this workload
// (a 5 Hz UI and two slow I2C sensors) is nowhere near compute-bound. The C3's
// APB stays at 80 MHz either way, so I2C/UART timing is unaffected.
// Set to 160 to go back to the default.
#define CPU_FREQ_MHZ            80

// Blank the OLED after this long with no button activity. The panel is the
// single biggest continuous load after the radio (~12 mA), and a watch spends
// almost all of its time unobserved. 0 disables the timeout.
// Any button press wakes it; the vitals, sync and BLE all keep running.
#define DISPLAY_TIMEOUT_MS      30000

// A demo unit is meant to be looked at, and it has no buttons wired to wake it
// again, so the blanking timeout is off in DEMO_MODE regardless of the above.
#if DEMO_MODE
  #undef  DISPLAY_TIMEOUT_MS
  #define DISPLAY_TIMEOUT_MS    0
#endif

// Wake the display on motion, using the accelerometer already being read for
// step counting. DEFAULTS OFF, and that is deliberate: the step detector fires
// at 2.0 m/s2 of deviation, so any threshold low enough to catch a wrist-raise
// also fires on ordinary walking — which would hold the screen on for the whole
// walk and undo the timeout entirely. Telling a raise apart from a stride needs
// gesture detection (orientation change followed by stillness), not a
// threshold, and that is not something to enable untested. Set to 1 to
// experiment; the hook is wired up in pollAccelStep().
#define WAKE_ON_MOTION          0
#define WAKE_MOTION_MS2         6.0f    // deviation from rest that counts as a raise

// UI repaint interval. A full 128x64 frame at 100 kHz takes ~90 ms of blocking
// I2C, so the old 200 ms (5 fps) left the loop unable to sample for ~45% of
// wall-clock time — which is what dropped button presses and made the heart-rate
// detector miss beats. Nothing on screen changes faster than the 1 Hz seconds
// counter, so 1 fps loses no information and cuts the bus duty cycle to ~9%.
// Screen changes repaint IMMEDIATELY regardless, so the UI still feels instant.
#define DRAW_INTERVAL_MS        1000

// MAX30105 LED currents. The firmware only ever reads the IR channel (getIR()),
// so the RED LED is pure waste — it was pulsing at full current for a value
// nothing reads. 0 turns it off.
#define MAX_LED_RED             0x00
#define MAX_LED_IR              0x1F    // full current while a finger is present

// Drop the IR LED to a proximity-detect level after this long with no finger.
// Full current only matters once you are actually measuring a pulse. Set
// MAX_IDLE_DIM to 0 if finger detection ever becomes unreliable on hardware.
#define MAX_IDLE_DIM            1
#define MAX_LED_IR_IDLE         0x0F    // ~half current while idle
#define MAX_IDLE_AFTER_MS       10000
// Finger-present threshold on the raw IR reading. The idle threshold is scaled
// down with the LED current, since the reflected signal scales with it.
#define MAX_FINGER_THRESHOLD    50000
#define MAX_FINGER_THRESH_IDLE  24000

// ── UI timing ────────────────────────────────────────────────────────────────
#define BOOT_BAR_MS     2000            // how long the loading bar takes to fill

// ── Diagnostics ──────────────────────────────────────────────────────────────
#define DEBUG_SERIAL    1   // 1 = verbose [watch]/[net] logs over USB; 0 = quiet (errors only)

// ── Auto-orientation (MPU6050 accel + gyro) ─────────────────────────────────
// The UI is re-rotated so it always reads upright, whichever way the watch is
// turned. Gravity direction from the accelerometer gives the absolute angle;
// the gyro gates it (no re-orienting mid-gesture). Hysteresis is time-based.
//
// OLED-only: a character LCD cannot rotate its frame, so an LCD build forces
// this off no matter what is written below.
#if DISPLAY_TYPE == DISPLAY_LCD1602
  #undef  ORIENT_ENABLE
  #define ORIENT_ENABLE 0
#endif
#define ORIENT_ENABLE         1   // 0 to force the natural mounting and skip all of this
#define ORIENT_HOLD_MS        500  // candidate must persist this long before rotating
#define ORIENT_MOTION_RAD_S   2.5f // gyro speed above this = "moving, don't flip"
#define ORIENT_FLAT_MS2       5.0f // |g| projected on x-y below this = watch lying flat
// A flaky/disconnecting MPU can return garbage (zeros, huge or NaN values). Only
// trust the reading for a rotation when its magnitude looks like real gravity.
#define ORIENT_MIN_G_MS2      4.0f // readings below this are noise, not gravity
#define ORIENT_MAX_G_MS2      20.0f // readings above this are garbage too

// ── Bluetooth LE control (M4 controller link) ────────────────────────────────
// The watch advertises a GATT service that ANY BLE device (a phone app, or the
// web app via Web Bluetooth) can connect to. BLE is the CONTROLLER, not the data
// path: it pairs the watch (sets WiFi SSID/pass + the device token), syncs its
// clock ("dates and etc"), and issues commands. Health data still travels to the
// backend DIRECTLY over WiFi (/ingest) — BLE never carries readings.
#define BLE_ENABLE        1

// A demo unit must not advertise. This override is here rather than at the
// definition so BLE_ENABLE reads normally for the product build.
#if DEMO_MODE
  #undef  BLE_ENABLE
  #define BLE_ENABLE      0
#endif
#define BLE_DEVICE_NAME   "FitnessAI Watch"
#define BLE_SERVICE_UUID  "0000F1A0-0000-1000-8000-00805F9B34FB"
#define BLE_UUID_SSID     "0000F1A1-0000-1000-8000-00805F9B34FB"
#define BLE_UUID_PASS     "0000F1A2-0000-1000-8000-00805F9B34FB"
#define BLE_UUID_TOKEN    "0000F1A3-0000-1000-8000-00805F9B34FB"
#define BLE_UUID_TIME     "0000F1A4-0000-1000-8000-00805F9B34FB"
#define BLE_UUID_CMD      "0000F1A5-0000-1000-8000-00805F9B34FB"
#define BLE_UUID_NAME     "0000F1A6-0000-1000-8000-00805F9B34FB"
#define BLE_UUID_STATE    "0000F1A7-0000-1000-8000-00805F9B34FB"

// Bridge characteristics. BLE was originally control-only ("health data is NOT
// carried over BLE"), which meant a phone could pair the watch but not relay for
// it. These two make the phone a data bridge, which is the cheapest route to a
// watch that stays synced away from a known network.
//   DATA — notify: batches of queued readings, newline-separated CSV
//   ACK  — write:  the highest seq the phone has CONFIRMED the backend accepted
#define BLE_UUID_DATA     "0000F1A8-0000-1000-8000-00805F9B34FB"
#define BLE_UUID_ACK      "0000F1A9-0000-1000-8000-00805F9B34FB"

// Readings per notification. Keep the packet inside the negotiated MTU: the
// default BLE MTU is 23 bytes (20 usable), and the ESP32 asks for more, but a
// phone is free to refuse. At ~34 bytes of CSV per reading, 4 fits comfortably
// inside a 247-byte MTU with headroom for a short phone that only grants less.
#define BLE_BATCH_READINGS  4

// ── Cloud sync (Milestone 4/5) ───────────────────────────────────────────────
// Device tokens are issued by the web app (Devices page -> /device/pair) and
// entered into the watch's setup portal. Readings POST to BACKEND_URL/ingest/
// with `Authorization: Bearer fit_...`. The backend is FastAPI (Vercel).
#define BACKEND_URL         "https://backend-seven-topaz-23.vercel.app"
#define INGEST_PATH         "/ingest/"  // POST WatchSyncPayload JSON (Bearer token)
#define APP_VERSION         "0.4.0"      // reported in the payload's app_version

// Sync cadence. Readings are captured locally while offline and flushed in
// batches when the watch is connected, so a lost signal never loses data.
#define READING_INTERVAL_MS 60000        // capture one reading every minute
#define SYNC_INTERVAL_MS    300000       // attempt a batch upload every 5 min
#define SYNC_RETRY_MS       30000        // if an upload fails, retry sooner than the interval
#define SYNC_MAX_BATCH      24           // readings per HTTP POST (keeps payloads small)
#define SYNC_QUEUE_MAX      240          // in-RAM offline queue depth (~= 4 h of readings)

// ── Setup captive portal (M4) ────────────────────────────────────────────────
// When unpaired the watch broadcasts an open SoftAP named `FitnessAI Watch` (the
// same name as the BLE advertisement — see BLE_ADV_NAME) and serves a
// phone-friendly page on 192.168.4.1 for WiFi credentials + device token.
#define AP_SSID_NAME       "FitnessAI Watch"
#define AP_PASSWORD        nullptr        // open AP (throwaway provisioning network)
#define PORTAL_IP          192, 168, 4, 1 // SoftAP DHCP gateway (host of the portal)

// NVS namespace + keys — where WiFi creds, the device token and the `paired`
// flag survive reboots.
#define NVS_NAMESPACE       "fitnessai"
#define NVS_KEY_PAIRED      "paired"
#define NVS_KEY_SSID        "ssid"
#define NVS_KEY_PASS        "pass"
#define NVS_KEY_TOKEN       "token"
#define NVS_KEY_NAME        "devname"
#define NVS_KEY_APPASS      "appass"    // WPA2 key for the phone-link SoftAP

// ── Phone link SoftAP (watch broadcasts, phone joins) ────────────────────────
// Separate from the provisioning portal above. The watch raises a WPA2-protected
// access point that the user's phone joins; the phone then talks to the watch at
// PORTAL_IP while keeping its own internet over cellular, and relays data on.
//
// The SSID gets the low 3 bytes of the MAC appended so two watches in the same
// room do not collide: "FitnessAI-A4B1C2".
#define LINK_AP_PREFIX      "FitnessAI"

// WPA2 refuses anything shorter than 8 characters. Below this the AP would fall
// back to OPEN, which is a silent security hole -- the firmware refuses to start
// the link AP instead. The password comes from the user's web settings.
#define LINK_AP_MIN_PASS    8

// Drop the AP again after this long with no phone joined. A SoftAP keeps the
// radio receiving continuously (~93 mA on this chip), which is the single most
// expensive thing a battery watch can do, so it must not idle up forever.
// 0 = stay up until told otherwise.
#define LINK_AP_IDLE_MS     120000

// ── Simulator build (Wokwi) ──────────────────────────────────────────────────
// Activated ONLY by -DSIM_BUILD=1 on the compiler command line, which is what
// watch/sim/simctl.py passes. A normal `arduino-cli compile` or an Arduino IDE
// build never defines it, so the hardware firmware is completely unaffected by
// everything below. See watch/sim/README.md.
//
// Three things differ in the simulator, and each is a limit of the emulator,
// not a choice:
//   1. BLE off      — Wokwi does not emulate the Bluetooth controller at all.
//                     bleStart() would block forever on a stack that never
//                     comes up. WiFi *is* emulated, so only BLE is dropped.
//   2. Battery ADC  — pointed at GPIO3, where diagram.json puts a slide pot.
//                     This is the one place the sim is AHEAD of the hardware:
//                     it exercises the M7 power code before the divider exists.
//   3. HR synthetic — no MAX30105 part exists in Wokwi. See sim.h.
#ifndef SIM_BUILD
#define SIM_BUILD 0
#endif

#if SIM_BUILD
  #undef  BLE_ENABLE
  #define BLE_ENABLE          0

  #undef  PIN_BATT_ADC
  #define PIN_BATT_ADC        3       // slide potentiometer stands in for the divider

  // The pot spans the full 0-3.3 V rail, and BATT_DIVIDER_RATIO doubles it, so
  // the firmware sees a 0-6.6 V "cell". Handy for testing: sliding down walks
  // the UI through 100% -> LOW -> critical-radio-shed without a bench supply.

  // Optional: let the simulated watch join Wokwi's virtual network. Off by
  // default so a sim run is deterministic and offline. Turn on to exercise
  // wifiTick()/syncTick() against the real backend from inside the simulator.
  #ifndef SIM_WIFI
  #define SIM_WIFI            0
  #endif
  #define SIM_WIFI_SSID       "Wokwi-GUEST"   // Wokwi's open virtual AP
  #define SIM_WIFI_PASS       ""
#endif

// ── Shared types ─────────────────────────────────────────────────────────────
// These live here, not in the .ino, because the Arduino builder auto-generates
// forward prototypes for every function and inserts them straight after the
// #includes — i.e. BEFORE any type declared in the sketch body. Any function
// whose signature mentions one of these types would then fail to compile
// ("was not declared in this scope"). Declaring them in a header dodges that
// entirely and keeps the sketch safe to reorder.

enum Screen { SCREEN_BOOT, SCREEN_HOME, SCREEN_HR, SCREEN_STEPS, SCREEN_STATUS,
              SCREEN_SYNC, SCREEN_PAIR, SCREEN_MOTION };

// One debounced tactile button. Taps fire on RELEASE so that a hold does not
// also register as a tap; see updateButton() in the sketch.
struct ButtonState {
  bool lastRaw;         // last raw read (for change detection)
  bool stable;          // debounced level (true = pressed)
  uint32_t lastChange;  // when the raw level last changed
  uint32_t holdSince;   // when the press started (for hold detection)
  bool tapEdge;         // set on RELEASE of a short press — cleared by consumer
  bool holdEdge;        // set when a press crosses BTN_HOLD_MS — cleared by consumer
  bool held;            // this press already counted as a hold (suppresses the tap)
};
