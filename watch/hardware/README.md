# FitnessAI Watch — Schematic

KiCad 10 project for the watch. Lives in the repo so the schematic versions alongside
the firmware it describes.

```
fitness watch.kicad_sch     the schematic  (GENERATED — see below)
fitness watch.kicad_pro     project file   (net classes are written by the script)
fitness-watch.kicad_sym     symbol library for the breakout modules
sym-lib-table               registers that library with the project
generate_schematic.py       the netlist, as code
regenerate.sh               one command: generate + ERC + every export
export/                     PDF / SVG / netlist / BOM
erc.rpt                     last ERC run
esp-c3-super-mini.pretty/   footprint library (empty — there is no PCB yet)
```

**Rev B · A2 · ERC: 0 errors, 0 warnings.**

---

## Rebuild it

```bash
./regenerate.sh
```

That runs `generate_schematic.py`, then ERC, then the PDF / SVG / netlist / BOM exports,
and prints the ERC summary. Override the KiCad location with `KICAD_CLI=...` if yours
isn't at `~/AppData/Local/Programs/KiCad/10.0/bin/kicad-cli.exe`.

## The schematic is generated — edit the script, not the sheet

`fitness watch.kicad_sch` is written by `generate_schematic.py`. Change the netlist
there and re-run it.

The first version of this schematic had every symbol placed and **zero** wires — ERC
reported around 40 unconnected pins and the file documented nothing. It was a parts list
arranged on a page. Rather than hand-wire it once and let it drift, the connectivity now
lives as data next to the pin assignments it has to agree with
(`watch/firmware/fitness_watch/config.h`).

Connections are made by **net label**: every pin gets a short stub and a label, and
identically-named labels are the same net. The exceptions are the two resistor dividers,
drawn with real wires and a junction — a divider is where label-style connection hides
the topology, and the sense node is what a builder is most likely to get wrong.

Editing the sheet by hand in KiCad works fine; just know the next run overwrites it.

## What "generated" also buys

Because the sheet is data, everything derived from it stays in step:

- **Block frames** are computed from the parts inside them, so moving a symbol can never
  leave a box behind in the wrong place.
- **BOM fields** (Manufacturer / MPN / Description / Fit) live next to the netlist entry
  they describe, so `export/fitness-watch-bom.csv` is orderable rather than a value list.
- **Net classes** are written into the `.kicad_pro` by the same script (Power / I2C /
  Analog), preserving everything else in that file.
- **DNP** parts are marked in the data, so the fit-option circuitry is drawn and costed
  without implying it must be built.

---

## Power: Rev B — one cable charges the cell *and* runs the watch

```
  USB-C ──┬── TP4056 (charge) ── cell ── OUT+ ── Q1 (P-MOS) ── MT3608 @5.1V ── D1 ──┐
          │                                       ▲                                 │
          └── D3 ──────────────────────────────┐  │ gate: R6 10k up to VBUS_CHG      │
                                               │  │       R5 1M  down to GND         │
                                               ▼  │                                  ▼
                                          ESP32 "5V" pad  ◄──────────────────────────┘
                                               ▲
                            the module's own USB-C ─┘   (same copper — programming only)
```

**Q1 is the switch, and it decides for itself.** Cable in → its gate is pulled to ~4.95 V
while its source sits at ≤ 4.2 V, so it turns off: the boost is dead and D3 runs the
watch straight from the cable while the charger has the cell to itself. Cable out → R5
pulls the gate to ground, Q1 turns on, the boost starts, and D1 feeds the 5V pad at
4.75 V. No firmware, no relay, microseconds, and no failure mode where a crashed sketch
is also a dead watch.

| | Gate | Source | Vgs | Q1 | 5V pad |
|---|---|---|---|---|---|
| cable in | 4.95 V | ≤ 4.20 V | ≥ +0.75 V | off | 4.65 V via D3 |
| cable out | 0 V | 3.70 V | −3.70 V | on | 4.75 V via D1 |
| programming cable | — | — | — | either | 5.00 V direct (both diodes blocked) |

Three things that must be right, all called out on the sheet:

1. **The MT3608 must be set to 5.1 V at TP2 before it is wired to anything.** These
   boards ship at an arbitrary setting and can output up to 28 V.
2. **Q1's source goes on `VCELL`, drain on `VBATSW`.** Reversed, the body diode keeps the
   boost powered with the cable in and the cell "charges" from itself — silently.
3. **R11 is not optional.** Without it the charger's input cap is discharged only by the
   1 MΩ gate pull-down, the handover takes seconds instead of ~1 ms, and the watch browns
   out on every unplug.

Full reasoning, the calculations, the options ladder and the build order:
**[../POWER.md](../POWER.md)**.

### What changed from Rev A

Rev A OR-ed a boost into the 5V pad with one Schottky and gave the charger its own USB
socket. That worked, but it needed **two cables** and could never charge while running,
and the charge-from-itself loop was prevented by a build note rather than by the
topology. Rev B adds Q1 + R5/R6 (load share), R11 (bleeder), D3 (cable branch) and C5
(handover hold-up) — about a dollar of parts — and the loop becomes impossible to wire.

It also moves USB detection from `+5V` to `VBUS_CHG`. On `+5V` the divider read 2.50 V
with a cable and 2.38 V on battery; 120 mV apart is inside the C3 ADC's own error.

---

## Notes on the design

- **Parts are breakout modules, not bare ICs**, because that is what gets soldered. The
  symbols carry module pinouts (`VIN/GND/SCL/SDA`), not the QFN pinout of a raw MAX30102.
- **Footprints are deliberately blank.** There is no PCB and this is a hand-wired build,
  so assigning SMD footprints would be fiction. The BOM carries Manufacturer / MPN /
  Description / Fit instead, which is what you actually order and solder from. The one
  place this costs something is Q1: it uses the generic `Device:Q_PMOS` symbol with
  `AO3401A` in the value and MPN fields rather than the manufacturer symbol, because the
  manufacturer symbol only differs in pad numbering that nothing here consumes.
- **Datasheet fields are blank on purpose.** Manufacturer + MPN are populated, which puts
  the datasheet one search away; inventing URLs would be worse than leaving them empty.
- **No I2C pull-ups on the sheet.** All three modules carry their own; together they
  already measure ~1.1 kΩ, which is at the strong end of usable. Adding more would make
  it worse. See `watch/README.md` → Resistors.
- **The buttons are active-high** (`GPIO → 330 Ω → switch → 3V3`) to match
  `BTN_ACTIVE_HIGH 1` in `config.h`, with the pin in `INPUT_PULLDOWN`. The 330 Ω is not a
  pull-up — it limits current if the pin is ever driven LOW while the button is held.
- **`AD0` is tied to GND** so the MPU6050 address is deterministically `0x68` rather than
  relying on the breakout's internal pulldown.
- **The sense divider taps `OUT+`, not `BAT+`**, so it stops drawing current when the
  protection circuit trips.
- **TP1–TP6 exist because the build order is a sequence of measurements** — TP2 is where
  the MT3608 trimpot gets set, TP1/TP5 are the pair you compare to calibrate
  `BATT_CAL_SCALE`, and TP3 is where you confirm the handover doesn't brown out.
- **R9/R10 are drawn DNP.** They divide the TP4056's `CHRG` pad down for GPIO0, which
  turns the status bar's `USB` into an exact `CHG` vs `USB`. Optional because it needs a
  wire soldered to an LED cathode, and because `USB_SENSE` plus a rising cell voltage is
  already a decent guess.
- **The sensor is labelled MAX30102** here while the firmware says MAX30105. Both answer
  at `0x57`, both are driven by the SparkFun MAX3010x library, and the firmware's
  `setup(..., ledMode = 2, ...)` selects Red+IR — exactly the two LEDs a MAX30102 has.
  Either part works.

## Regenerating the exports by hand

`regenerate.sh` does all of this; the individual commands are:

```bash
KICAD=~/AppData/Local/Programs/KiCad/10.0/bin/kicad-cli.exe
"$KICAD" sch erc            --output erc.rpt --severity-error --severity-warning "fitness watch.kicad_sch"
"$KICAD" sch export pdf     --output export/fitness-watch-schematic.pdf "fitness watch.kicad_sch"
"$KICAD" sch export svg     --output export "fitness watch.kicad_sch"
"$KICAD" sch export netlist --output export/fitness-watch.net "fitness watch.kicad_sch"
"$KICAD" sch export bom     --output export/fitness-watch-bom.csv \
  --fields 'Reference,Value,MPN,Manufacturer,Description,Fit,${DNP}' \
  --labels 'Ref,Value,MPN,Manufacturer,Description,Fit / build note,DNP' \
  --group-by '' --sort-field Reference "fitness watch.kicad_sch"
```

Note the empty `--group-by`. Grouping merges parts whose Fit notes differ into an
unreadable comma-list, and — worse — puts a single DNP flag on a row that mixes fitted
and unfitted resistors. One row per part.
