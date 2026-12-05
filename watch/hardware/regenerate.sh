#!/usr/bin/env bash
# Rebuild the schematic and every export from generate_schematic.py.
# One command, so the PDF/SVG/netlist/BOM can never drift from the netlist.
set -euo pipefail
cd "$(dirname "$0")"
KICAD="${KICAD_CLI:-$HOME/AppData/Local/Programs/KiCad/10.0/bin/kicad-cli.exe}"
SCH="fitness watch.kicad_sch"

python generate_schematic.py

"$KICAD" sch erc            --output erc.rpt --severity-error --severity-warning "$SCH"
"$KICAD" sch export pdf     --output export/fitness-watch-schematic.pdf "$SCH"
"$KICAD" sch export svg     --output export "$SCH"
"$KICAD" sch export netlist --output export/fitness-watch.net "$SCH"
# No --group-by: grouping merges parts whose Fit notes differ, and would put one
# DNP flag on a row mixing fitted and unfitted resistors. One row per part.
"$KICAD" sch export bom     --output export/fitness-watch-bom.csv \
  --fields 'Reference,Value,MPN,Manufacturer,Description,Fit,${DNP}' \
  --labels 'Ref,Value,MPN,Manufacturer,Description,Fit / build note,DNP' \
  --group-by '' --sort-field Reference "$SCH"

echo
tail -n 6 erc.rpt
