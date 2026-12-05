# FitnessAI Watch — Battery & Power

How to run the watch off a rechargeable Li-ion cell, charge it from one cable, and
switch between cable and battery automatically. Firmware (`power.h` / `power.cpp`) is
done; this is the hardware it expects.

> **Status:** schematic is **Rev B** (`hardware/`, KiCad 10, ERC clean, exported to
> `hardware/export/`). Hardware **not built yet**, so `PIN_BATT_ADC`, `PIN_USB_SENSE`
> and `PIN_CHG_STAT` all ship as `-1` (disabled) — an unwired ADC pin floats and would
> report a random percentage. The status bar keeps showing `USB` exactly as before.
> **Set them the moment the dividers are soldered.**

---

## The two questions, answered first

### 1. Can the `5V` pin take power in *and* out?

Yes — and that is the problem, not the solution.

On the ESP32-C3 SuperMini the `5V` pad **is** USB VBUS. Same copper, no switch, no
regulator, and no diode you can count on (some clone revisions have one, some don't,
and the silkscreen never says which you bought). So current flows in whichever
direction the voltage difference pushes it:

- **In** — this is how you power the board from a battery. Fine.
- **Out** — inject 4.75 V there and the board's own USB-C receptacle now has 4.75 V on
  its VBUS pin. Plug that into a *powered-down* laptop and your cell starts feeding the
  host's VBUS rail. Nothing dramatic happens; the battery just quietly dies.

Because you cannot control the direction, "the 5V pin is bidirectional" gives you no
mechanism at all. **Every design here needs an external part to enforce direction** —
that is what the Schottkys D1/D3 do. There is no way to insert anything in series
between that pad and the module's own USB connector without cutting a trace, so the
correct move is to arbitrate *upstream* of it and accept that the pad floats at 4.75 V
while running on battery.

### 2. Can a GPIO switch pick the source when USB is detected?

Not for the *power path*, no. Four reasons, in order of how badly each one bites:

1. **Bootstrap.** A GPIO only exists while the chip has power. Unplug USB and the supply
   is gone *before* any code runs. For firmware to switch the battery in, the battery
   would have to already be switched in. The only safe default is "battery connected",
   at which point the GPIO can never turn it *on* — only off.
2. **Switching glitch.** Any firmware-mediated changeover is break-before-make on a
   millisecond timescale. The 3.3 V rail collapses long before that, so the chip browns
   out on every plug and unplug — and each brownout is a reset, which restarts the
   very code that was supposed to manage the switch.
3. **Drive.** A C3 GPIO sources tens of milliamps at 3.3 V. It cannot switch a 5 V rail
   carrying 300 mA peaks. It can only drive a MOSFET gate or a load switch's `EN` pin —
   at which point the FET is doing the work and the GPIO is redundant.
4. **Failure coupling.** Put the power path under firmware control and a crashed sketch
   becomes a dead watch. Arbitration should be the one thing that cannot be broken by a
   bad build.

**The rule:** arbitration must be autonomous — a voltage comparison, decided by a diode
or a self-biased FET, in microseconds. GPIOs get the *sensing* job instead: `USB_SENSE`
tells the firmware a cable is in, and `CHG_STAT` (optional) tells it whether the charger
is still going. That is genuinely useful, and it is what the Rev B sheet wires up.

**Your instinct was right about the switch, just not about what drives it.** Rev B does
use a switch that changes where power comes from when USB appears. It is a P-channel
MOSFET (Q1), and it detects USB itself with two resistors.

---

## The options, cheapest first

| | Topology | Cables | Charge while running? | Efficiency | Cost | Verdict |
|---|---|---|---|---|---|---|
| **0** | Schottky OR only *(Rev A)* | 2 | no | 61 % | ~$4 | works, but two cables is not a product |
| **1** | **+ P-MOS load share *(Rev B)*** | **1** | **yes** | **61 %** | **~$5** | **build this** |
| 2 | Integrated power-path module | 1 | yes | ~65 % | ~$20 | buy the answer if you'd rather not solder a FET |
| 3 | Power-path IC + buck-boost → 3V3 | 1 | yes | ~90 % | ~$15 + SMD | the real product answer; needs a board mod |

**Tier 2** is a board like the Adafruit PowerBoost 1000C (MCP73871 charger with a proper
power path + TPS61090 boost). One module, one micro-USB, charge-while-running handled
internally, and it breaks out `EN` (soft power-off) and `LBO` (hardware low-battery) —
which is, incidentally, the one legitimate place a GPIO belongs in this circuit.

Avoid the tempting **IP5306** power-bank modules. They do charger + boost + power path
on one $1.50 board, but they auto-shut-down when the load drops below roughly 45–100 mA.
This watch draws ~55 mA. It would switch itself off at random.

**Tier 3** deletes the whole 3.7 V → 5 V → 3.3 V detour, which is where 39 % of the pack
goes. It means feeding 3.3 V straight to the `3V3` pad, which means the SuperMini's own
ME6211 has to be taken out of circuit (cut its input trace) so two regulators aren't
driving one node. That is a real board modification and a different class of build —
worth doing when the enclosure is settled, not now.

---

## Rev B: the design on the sheet

```
        one USB-C cable  ->  the TP4056 module's own socket
                 |
      VBUS_CHG --+-------------+-----------+-------------+
                 |             |           |             |
            TP4056 IN+     R11 10k     R6 10k        D3 1N5819
                 |         bleeder         |             |
            cell BAT+/-                    |             v
                 |                         |          +5V  (the SuperMini's 5V pad,
              OUT+ = VCELL                 |           |    which is its own USB VBUS)
                 |                         |           ^
                 +---- Q1 (P-MOS) ---- VBATSW          |
                        gate <----------+              |
                          |                            |
                        R5 1M                    D1 1N5819
                          |                            ^
                         GND                           |
                                        MT3608 boost @ 5.1 V  <--- VBATSW
```

**Q1 is the switch.** Source on `VCELL`, drain on `VBATSW`, gate divided down from
`VBUS_CHG` by R6/R5 (10 k / 1 M):

| Cable | Gate | Source | Vgs | Q1 | Result |
|---|---|---|---|---|---|
| **out** | 0 V (pulled by R5) | 3.7 V | −3.7 V | **on** | boost runs, D1 feeds the 5V pad at 4.75 V |
| **in** | 5.0 × 1M/1.01M = 4.95 V | ≤ 4.2 V | ≥ +0.75 V | **off** | boost dead, D3 runs the watch, charger has the cell to itself |

Three things make it work:

- **Source on the cell, drain on the boost.** A P-MOSFET's body diode runs drain →
  source. This orientation points it `VBATSW → VCELL`, so when Q1 is off nothing sneaks
  through to the boost. Wire it backwards and the body diode keeps the boost alive with
  the cable in — which is exactly the Rev A hazard Q1 exists to eliminate.
- **It must be a logic-level part.** The gate drive is only whatever the cell happens to
  be. AO3401A's datasheet gives **Vgs(th) −0.5 V min, −2.0 V max**, so at a 3.7 V cell the
  worst-case part still has 1.7 V of overdrive. An IRF9540 (Vgs(th) up to −4 V) has none —
  it simply never turns on. Logic-level P-channel parts are essentially SOT-23-only, so
  this is the one surface-mount part in the build; use a SOT-23-to-DIP adapter on a
  breadboard.
- **Watch the end-of-discharge corner.** Rds(on) is only characterised down to Vgs = −4.5 V
  (54 mΩ) and −2.5 V (85 mΩ). At a 3.0 V cell a worst-case part has just 1.0 V of overdrive
  and Rds(on) climbs well past those figures. It stays tolerable because the firmware sheds
  the radio at `BATT_CRIT_MV` = 3.4 V, so the 460 mA Wi-Fi peak never coincides with the
  weakest gate drive — the load-shedding rule and Q1's worst corner protect each other.
- **The gate pull-up comes from `VBUS_CHG`, never from `+5V`.** Tempting, but `+5V` is
  driven by the boost at 4.75 V on battery — the gate would pull up, turn Q1 off, kill
  the boost, drop `+5V`, turn Q1 back on. A 5 V oscillator.

### The Rev A hazard is now structural

Rev A forbade wiring the charger's input to the `5V` pin, because that made a loop where
the battery charged from itself (boost → 5V → charger → cell → boost). It never
terminates, the cell drains faster than with no charger at all, and nothing gets hot
enough to notice.

In Rev B that loop **cannot form**:

- Cable **in** → Q1 off → boost has no input → `VBOOST` = 0 → D1 blocked.
- Cable **out** → `VBUS_CHG` = 0 → the charger is below its own UVLO and off; D3 blocks
  any return from `+5V`.

It is no longer a rule you have to remember. It is a topology that cannot do it.

### R11 is not optional

Without a bleeder, the TP4056's ~10 µF input capacitor is discharged only by the 1 MΩ
gate pull-down. `VBUS_CHG` — and therefore the gate — would coast down over **seconds**
after unplug, and the watch would brown out waiting for its own boost to start. 10 kΩ
drops it in ~0.5 ms. This is the least obvious part on the sheet and the one that
decides whether the design works.

### C5 covers the handover

Unplug → gate falls (~0.2 ms) → MT3608 restarts (~1 ms). For that whole gap the 5 V node
is held by C5 alone, and it has to stay above the ME6211's dropout:

```
C = I·t / ΔV = 55 mA × 1.2 ms / (4.65 − 3.60 V) = 63 µF minimum
```

220 µF gives 3.5× margin, which is the right amount for a number nobody has measured
yet. Watch TP3 on a scope during an unplug before trusting it; if the gap is longer than
1.2 ms, go to 470 µF.

### What still isn't perfect

- **On battery, the `5V` pad sits at 4.75 V** and so does the SuperMini's USB-C VBUS pin.
  Unavoidable without cutting the board's VBUS trace. Don't leave the watch plugged into
  an unpowered host.
- **Programming cable in, charge cable out** → the boost idles into a blocked diode
  (5.1 − 0.35 = 4.75 V loses to VBUS's 5.0 V) and burns its ~2 mA quiescent from the
  cell. Only while you're flashing.
- **A weak cable** (`VBUS_CHG` below ~4.0 V) erodes Q1's turn-off margin; it partly
  conducts, the boost starts, and the load runs from the cell while the charger charges
  it. Inefficient, not dangerous — D3 still blocks the return path. Use a decent cable.

---

## Sense dividers

```
VCELL (= TP4056 OUT+) ──[R3 100k]──┬──> GPIO3        ← PIN_BATT_ADC
                                   ├──[C4 100nF]── GND
                                   └──[R4 100k]──── GND

VBUS_CHG ──[R7 100k]──┬──> GPIO1                     ← PIN_USB_SENSE
                      └──[R8 100k]── GND
```

- Halving the cell puts a full 4.2 V at 2.1 V, inside ADC1's 11 dB range.
- 2 × 100 kΩ draws **21 µA** — low enough to leave connected forever.
- **Must be ADC1 (GPIO 0–4).** ADC2 stops responding the moment Wi-Fi is on.
- Tap `OUT+`, not `BAT+`, so the divider stops drawing when protection trips.

**The USB divider taps `VBUS_CHG`, not `+5V` — this changed in Rev B.** On the `+5V` node
it would read 2.50 V with a cable and 2.38 V on battery (4.75 V through D1). 120 mV apart
is inside the C3 ADC's own error, so `USB_PRESENT_MV` could never separate them. From
`VBUS_CHG` it is 2.50 V versus 0 V.

The firmware uses `analogReadMilliVolts()` (per-chip eFuse calibration) and averages 16
samples. Percentage comes from an interpolated Li-ion discharge curve, not a straight
line — a linear 3.3–4.2 V map would call a half-empty cell ~55 %.

**Calibrate once:** compare TP1 (multimeter) against the watch's Sensors screen, then set
`BATT_CAL_SCALE` in `config.h` to `multimeter ÷ watch`.

### Optional: exact charge state (R9/R10, drawn DNP)

The TP4056's `CHRG` pad is open-drain — low while charging, high-Z when done. It gives
you the `CHG` vs `USB` distinction in the status bar for free.

**Do not wire that pad straight to a GPIO.** When the charger is idle the node is pulled
toward 5 V through the status LED, past the C3's 3.6 V absolute maximum. It gets the same
100 k/100 k divider as everything else (R9/R10 → GPIO0), and it needs a wire soldered to
the CHRG LED's cathode, which is why it's marked DNP on the sheet rather than assumed.

Skip it and `USB_SENSE` plus a rising cell voltage is a perfectly good guess.

---

## Honest efficiency note

Boosting 3.7 V up to 5 V so the board's LDO can drop it back to 3.3 V is lossy:

```
boost (~88%) × LDO (3.3 / 4.75 = 69%)  ≈  61% overall
```

At the measured ~160 mW steady draw the cell supplies ~260 mW ≈ **70 mA at 3.7 V**.
A 500 mAh cell gives roughly **7 hours**; 1000 mAh gives ~14.

Feeding a regulated 3.3 V straight to the `3V3` pin is ~90 % efficient — that is Tier 3,
and it needs the ME6211 taken out of circuit first. **The 5 V path buys automatic, safe
switchover at the cost of ~40 % of the runtime, and that is still the right trade until
the enclosure is settled.**

The real battery wins are in duty-cycling, not topology: blank the OLED on a timeout
(10–20 mA), shut the MAX30105 down when `fingerPresent` is false (~3 mA), and batch Wi-Fi
instead of holding an association. Those together matter far more than the regulator.

---

## Parts

Full orderable list with MPNs and per-part build notes:
**[hardware/export/fitness-watch-bom.csv](hardware/export/fitness-watch-bom.csv)**.

| Part | Spec | Notes |
|---|---|---|
| Li-ion cell | 1S, 500–1200 mAh | 18650 + holder, or a LiPo pouch (e.g. 503450) |
| Charger | **TP4056 *with* protection** | must have DW01A + FS8205; change Rprog to 4.7 k |
| Boost | MT3608 (adjustable) | **set to 5.1 V before connecting** |
| **Q1** | **AO3401A** (SOT-23) | **logic-level P-channel — not an IRF9540.** Pin 1 = G, 2 = S, 3 = D |
| Diodes | 2 × **1N5819** | 1 A Schottky |
| C5 | 220 µF 10 V low-ESR | the handover hold-up |
| Resistors | 2 × 330, 4 × 100 k, 2 × 10 k, 1 × 1 M | + 2 × 100 k more for the DNP charge-status option |
| Caps | 5 × 100 nF | four decoupling, one on the sense node |

**Delta from Rev A:** add Q1, D3, C5, R5, R6, R11 — one MOSFET, one diode, one
electrolytic, three resistors. About a dollar, and it turns two cables into one.

### Q1 on a breadboard

Q1 is one SOT-23 MOSFET — **2.9 × 1.3 × 1.1 mm**, smaller than the 100 nF decoupling
caps. It is not the size constraint in this build (see below), but it *is* the one
surface-mount part, so for bench work solder it to a **SOT-23-to-DIP adapter** and plug
that into the breadboard. Same part on the bench as in the watch, which is the point.

There is no good through-hole substitute, and the reason is `Rds(on)`, not current rating:

| Part | Package | Vgs(th) | Rds(on) | Drop at 70 mA | Verdict |
|---|---|---|---|---|---|
| **AO3401A** | SOT-23 | −0.5…−2.0 V | 54 mΩ @ −4.5 V | 4 mV | **use this** |
| BS250P and similar | TO-92 | −1…−3.5 V | 1–14 Ω | up to ~1 V | drops a volt before the boost sees it |
| IRF9540, FQP27P06 | TO-220 | −2…−4 V | spec'd at −10 V only | — | not logic-level; 3.7 V barely turns them on |

Buy ten AO3401A and twenty adapters — they cost pennies and you will cook one.

### Where the size actually goes

Approximate footprints, largest first, for when the enclosure work starts:

| | Size |
|---|---|
| Li-ion pouch (503450) | 50 × 34 × 5 mm |
| MT3608 module | ~36 × 17 mm |
| SSD1306 0.96" module | ~27 × 27 mm |
| TP4056 module | ~26 × 17 mm |
| ESP32-C3 SuperMini | ~22 × 18 mm |
| **C5** 220 µF radial electrolytic | ~6.3 mm dia × 11 mm — **the tallest part on the board** |
| **Q1** | 2.9 × 1.3 mm |

So the shrink levers, in order, are: swap C5 for a low-profile aluminium-polymer or a
tantalum D-case (7.3 × 4.3 × 4.1 mm), then replace the two modules with bare ICs on a
PCB. **Don't substitute ceramics for C5 naively** — a 100 µF 6.3 V X5R delivers roughly
half its rating at 4.7 V of DC bias, so it takes four to six of them to make 220 µF.

### Build order (the step that kills boards)

1. Charge the cell on the TP4056 alone. Confirm it stops at ~4.2 V.
2. Change Rprog from 1.2 k to **4.7 k** (255 mA) so a 500 mAh cell isn't charged at 2C.
3. Connect the boost to `OUT+/OUT−`. **Power it up with nothing on its output, put a
   multimeter on TP2, and turn the trimpot until it reads 5.10 V.** MT3608 boards ship at
   an arbitrary setting and can output up to 28 V — connecting one unadjusted is the
   single most common way these boards get destroyed.
4. Fit Q1, R5, R6, R11. **Diode-test between `VCELL` and `VBATSW` before powering
   anything**: it must conduct `VBATSW → VCELL` and block the other way. Backwards is the
   silent failure.
5. Add D1, D3 and C5, stripes toward the `5V` pad.
6. Verify the handover: run on battery, plug the cable in, unplug it, and watch TP3. It
   must never dip below 3.6 V.
7. Solder the sense dividers, set `PIN_BATT_ADC 3` and `PIN_USB_SENSE 1`, flash, calibrate.

Cell polarity into `B+`/`B−` is not reversible — check it twice.

---

## Firmware API (`power.h`)

| Call | Returns |
|---|---|
| `powerBegin()` / `powerTick()` | wired into `setup()` / `loop()`; no-ops when `PIN_BATT_ADC` is `-1` |
| `battMilliVolts()` | cell mV |
| `battPercent()` | 0–100 from the Li-ion curve |
| `usbPresent()` | external power |
| `battLow()` | under `BATT_LOW_MV` (3.5 V) — status bar shows `LOW` |
| `battCritical()` | under `BATT_CRIT_MV` (3.4 V) — **the radio is shut off** |
| `battLabel()` / `battDetail()` | `"87%"` for the status bar; `"4.06V 78% bat"` for the Sensors screen |

`battCritical()` shedding the radio is deliberate: Wi-Fi TX peaks near 300 mA, which is
exactly what collapses a nearly-empty cell into a brownout reset loop. Readings keep
queuing in RAM and flush on the next charge.

`PIN_CHG_STAT` is defined in `config.h` but not yet read by `power.cpp` — the pin
assignment is reserved so the schematic and the firmware agree; wiring it up is a small
follow-on once the R9/R10 option is actually fitted.
