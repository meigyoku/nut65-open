"""Host replay of three pinned debounce implementations. No device I/O."""
from pathlib import Path
import csv
import os
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
cu = root / ".upstream/cu/keyboards/leku"
qmk = root / ".upstream/qmk"
stock = qmk / "keyboards/leku/nut65"
delay = int(re.search(r'"debounce":\s*(\d+)', (stock / "keyboard.json").read_text())[1])
assert delay == 8 and "#define HS_DEBOUNCE" in (stock / "config.h").read_text()
assert "DEBOUNCE_TYPE ?= sym_defer_g" in (qmk / "builddefs/common_features.mk").read_text()
assert "hs_debounce.c" in (cu / "nut65cu/rules.mk").read_text()
assert "CU_DEBOUNCE_DEFAULT 8" in (cu / "nut65_shared/cu_debounce.h").read_text()
source = r"""
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
typedef uint16_t matrix_row_t;
typedef uint32_t fast_timer_t;
#define MATRIX_ROWS 6
#define MATRIX_COLS 15
static unsigned us;
#if defined(STOCK) || defined(COMMUNITY)
#define HS_DEBOUNCE
#define timer_read_fast() (us / 1000u)
#define timer_elapsed_fast(t) (timer_read_fast() - (t))
#ifdef COMMUNITY
static uint16_t threshold;
uint16_t cu_mode_debounce(void) { return threshold; }
void cu_mode_matrix_changed(void) {}
#include "nut65_shared/hs_debounce.c"
#else
#include "quantum/debounce/sym_defer_g.c"
#endif
#else
#define REALTIME_COUNTER_CLOCK 96000000u
#define chSysGetRealtimeCounterX() (us * 96u)
#define US2RTC(hz, t) ((hz) / 1000000u * (t))
#include "nut_debounce.c"
nut_settings_t nut_settings = NUT_DEFAULTS;
#endif
int main(int argc, char **argv) {
    if (argc < 4 || argc % 2) return 2;
#ifdef COMMUNITY
    threshold = atoi(argv[1])/10;
#elif !defined(STOCK)
    nut_settings.down = nut_settings.up = atoi(argv[1]);
#endif
    matrix_row_t raw[MATRIX_ROWS] = {0}, cooked[MATRIX_ROWS] = {0};
    debounce_init(MATRIX_ROWS);
    int i = 2;
    for (us = 0; us <= 50000; us += 100) {
        bool changed = i < argc && us == (unsigned)atoi(argv[i]);
        if (changed) {raw[2] = atoi(argv[i+1]); i += 2;}
        uint16_t old = cooked[2];
        if (debounce(raw,cooked,MATRIX_ROWS,changed)) {
            for (unsigned j = 0; j < 2; ++j)
                if ((old ^ cooked[2]) & (1u << j))
                    printf(" %c%c@%.1f", "AB"[j], (cooked[2] & (1u << j)) ? '+' : '-', us / 1000.0);
        }
    }
    return i != argc;
}
"""
# Each pair is a timestamp (microseconds) and the new state of the two switches.
cases = {
    "single": [0, 1, 30000, 0],
    "overlap": [0, 1, 5000, 3, 10000, 2, 30000, 0],
    "gap_1ms": [0, 1, 12000, 0, 13000, 1, 30000, 0],
}
# Exhaustively vary B down and A up around the 8 ms decision boundary.
# A remains down longer than the threshold and overlaps B in every trace.
for b in range(1, 9):
    for a in range(9, 25):
        cases[f"b{b}_a{a}"] = [0, 1, b*1000, 3, a*1000, 2, 40000, 0]
out = root / "build"
out.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory() as tmp, (out/"debounce.csv").open("w",newline="") as report:
    rows = csv.writer(report, lineterminator="\n")
    rows.writerow(["implementation","threshold_ms","case","raw_us_mask","debounced_edges_ms"])
    d = Path(tmp)
    for name in ("debounce.h", "timer.h", "ch.h", "chibios_config.h"):
        (d / name).touch()
    (d / "run.c").write_text(source)
    print("Synthetic 100 us sampling. Times in ms from first raw edge.")
    for label, opts, thresholds in [
        ("supplier", ["-DSTOCK", f"-DDEBOUNCE={delay}"], [80]),
        ("community", ["-DCOMMUNITY"], [80,10]),
        ("open", [], [80,40,10,5]),
    ]:
        exe = d / label
        subprocess.run([os.environ.get("CC","cc"), "-std=c11", "-O2", *opts, "-I", d, "-I", qmk,
                        "-I", cu, "-I", root / "firmware", d / "run.c", "-o", exe], check=True)
        for t in thresholds:
            traces = {}
            for name, events in cases.items():
                result = subprocess.check_output([exe, str(t), *map(str, events)], text=True).strip()
                traces[name] = result
                rows.writerow([label,t/10,name," ".join(map(str,events)),result])
            grid = [v for k,v in traces.items() if k.startswith("b")]
            both = sum(re.findall(r"[AB][+-]",v)==["A+","B+","A-","B-"] for v in grid)
            print(f"{label:10} {t/10:.1f} ms | both {both:3}/{len(grid)} | single {traces['single']} | overlap {traces['overlap']} | gap {traces['gap_1ms']}")
            if t == 80:
                assert traces["single"] == "A+@8.0 A-@38.0"
                assert traces["overlap"] == ("A+@8.0 B+@13.0 A-@18.0 B-@38.0" if label=="open" else "B+@18.0 B-@38.0")
                assert both == (128 if label=="open" else 92)
                assert sum("A+" not in v for v in grid) == len(grid)-both
            if t == 5:
                assert traces["gap_1ms"].count("A+") == 2
