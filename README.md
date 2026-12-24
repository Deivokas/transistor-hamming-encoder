# Transistor Hamming(7,4) Encoder

A Hamming(7,4) parity encoder built from **10 discrete S8550 PNP transistors** on a breadboard, verified
exhaustively by a **Zephyr RTOS test harness** running on an STM32 NUCLEO-F767ZI.

The board drives the four data bits, reads back the three parity bits produced by the transistor logic, and
compares them with a software reference encoder for all 16 possible inputs.

## What the circuit computes

Hamming(7,4) adds three parity bits to four data bits so that any single-bit error in the 7-bit codeword can
be located and corrected:

```
p1 = d1 ^ d2 ^ d4
p2 = d1 ^ d3 ^ d4
p3 = d2 ^ d3 ^ d4

codeword = p1 p2 d1 p3 d2 d3 d4
```

## Gate network

Five two-input XOR gates, each built from two S8550 PNP transistors with resistors (5 gates × 2 = 10
transistors). Three 3-input parities would normally need six 2-input XORs; because `p1` and `p2` both contain
`d1 ^ d4`, that term (X1) is computed once and shared, so five gates are enough:

```
G1:  X1 = d1 ^ d4
G2:  p1 = X1 ^ d2        = d1 ^ d2 ^ d4
G3:  p2 = X1 ^ d3        = d1 ^ d3 ^ d4
G4:  X4 = d2 ^ d3
G5:  p3 = X4 ^ d4        = d2 ^ d3 ^ d4

   d1 ──┐
        G1 ── X1 ──┬── G2 ── p1
   d4 ──┘   │      │    └── d2
            │      └── G3 ── p2
            │           └── d3
   d2 ──┐   │
        G4 ── X4 ───── G5 ── p3
   d3 ──┘   │           └── d4
```

## Wiring to the NUCLEO-F767ZI

| Signal | Direction | Arduino pin | STM32 pin |
|---|---|---|---|
| d1 | STM32 → circuit | D10 | PD14 |
| d2 | STM32 → circuit | D8  | PF12 |
| d3 | STM32 → circuit | D12 | PA6  |
| d4 | STM32 → circuit | D9  | PD15 |
| p1 | circuit → STM32 | D7  | PF13 |
| p2 | circuit → STM32 | D6  | PE9  |
| p3 | circuit → STM32 | D5  | PE11 |

The parity inputs use the STM32's internal pull-downs, so parity outputs that are not built yet read a stable 0.
This lets the circuit be tested gate by gate while it is being assembled. Pin assignments live in
`boards/nucleo_f767zi.overlay`.

## Schematic

KiCad 9 project in [hardware/](hardware/), [schematic PDF](docs/hamming_encoder.pdf).
ERC: 0 errors, 0 warnings.

![Breadboard: 10 S8550 transistors, wired to the NUCLEO-F767ZI](docs/breadboard.jpg)

## Test harness (Zephyr shell)

Connect to the board's serial console (`picocom -b 115200 /dev/ttyACM0`) and use:

| Command | What it does |
|---|---|
| `hamming test` | apply all 16 data words, compare all three parities with the reference |
| `hamming test 1` / `12` / `123` | check only the parities built so far |
| `hamming set <d1> <d2> <d3> <d4>` | hold one input pattern so nodes can be probed with a multimeter |

After driving the inputs, the harness waits 200 µs for the transistor gates to settle before reading the
outputs. The real gate delays are microseconds, so this leaves a wide margin.

## Result: 16/16 pass

```
d1 d2 d3 d4 | p1 p2 p3 got | p1 p2 p3 exp |
------------+-------------+-------------+------
 0  0  0  0 |  0  0  0    |  0  0  0    | PASS
 0  0  0  1 |  1  1  1    |  1  1  1    | PASS
 0  0  1  0 |  0  1  1    |  0  1  1    | PASS
 0  0  1  1 |  1  0  0    |  1  0  0    | PASS
 0  1  0  0 |  1  0  1    |  1  0  1    | PASS
 0  1  0  1 |  0  1  0    |  0  1  0    | PASS
 0  1  1  0 |  1  1  0    |  1  1  0    | PASS
 0  1  1  1 |  0  0  1    |  0  0  1    | PASS
 1  0  0  0 |  1  1  0    |  1  1  0    | PASS
 1  0  0  1 |  0  0  1    |  0  0  1    | PASS
 1  0  1  0 |  1  0  1    |  1  0  1    | PASS
 1  0  1  1 |  0  1  0    |  0  1  0    | PASS
 1  1  0  0 |  0  1  1    |  0  1  1    | PASS
 1  1  0  1 |  1  0  0    |  1  0  0    | PASS
 1  1  1  0 |  0  0  0    |  0  0  0    | PASS
 1  1  1  1 |  1  1  1    |  1  1  1    | PASS
ENCODER OK: 16/16 data words correct (checked parities: 123)
```

## Debugging

Weak logical 0, when one output measured **1.32 V** where a logic 0 was expected. The STM32F7's input-low
threshold is 0.3 × V<sub>DD</sub> ≈ 1.0 V, so 1.32 V sits in the undefined region between 0 and 1, and the
pin could read either value. The node wasn't being pulled down firmly enough against leakage and the
loading of the following stage. Adding a 1 kΩ pull-down brought the low level to 0.23 V, which is a needed
logical 0.

A missing wire was found by half-splitting: one parity failed for a subset of inputs and instead of checking every
connection, the signal was traced from the middle of the chain outwards with `hamming set` holding the inputs:
d4 arrived correctly, the far end of the base resistor did not, X4 was correct, and G5's input was wrong. The
fault lay between those last two points, a missing breadboard wire. Each measurement halved the search space.

## Simulation (KiCad 9 / ngspice)

A copy of the schematic in [`hardware/sim/`](hardware/sim/) drives d1-d4 with ideal sources and solves
the DC operating point. S8550 modelled as a Gummel-Poon PNP with β = 200 (other parameters default).

| Case | X4 pull-down | X4 simulated | X4 measured |
|---|---|---|---|
| d = 0 1 1 1 | 10 kΩ | **1.270 V** | 1.32 V |
| d = 0 0 0 1 | 10 kΩ | 0.871 V | - |
| d = 0 0 0 1 | 1 kΩ | **0.230 V** | 0.23 V |

The weak 0 comes from G5's Q10: with d4 = 1 its base current (127 µA) flows back into X4 through R14 and
then through the pull-down. The level depends on the input pattern: with d2 = d3 = 0, G4's own transistors
forward-bias their collector-base junctions and clamp X4 to ~0.87 V; with d2 = d3 = 1 there is no clamp.
A 1 kΩ pull-down keeps X4 below 0.25 V in all cases, well under the STM32 input-low threshold (~1.0 V),
at the cost of extra input current.

## Building

Requires a Zephyr workspace with `west`.

```bash
west build -p always -b nucleo_f767zi path/to/transistor-hamming-encoder
west flash
```

## Files

| File | Purpose |
|---|---|
| `src/main.c` | GPIO setup, software reference encoder, `hamming` shell commands |
| `boards/nucleo_f767zi.overlay` | data and parity pin assignments, gate equations |
| `prj.conf` | enables GPIO and the Zephyr shell |
| `CMakeLists.txt` | Zephyr application build file |

