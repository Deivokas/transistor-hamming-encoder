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

## Debugging notes

**Weak logic 0.** One output measured **1.32 V** where a logic 0 was expected. The STM32F7's input-low
threshold is 0.3 × V<sub>DD</sub> ≈ 1.0 V, so 1.32 V sits in the undefined region between 0 and 1, and the
pin could read either value. The node was not being pulled down firmly enough against leakage and the
loading of the following stage. Adding a **1 kΩ pull-down** brought the low level to **0.23 V**, a clean
logic 0 with good margin.

**Missing wire, found by half-splitting.** One parity failed for a subset of inputs. Instead of checking every
connection, the signal was traced from the middle of the chain outwards with `hamming set` holding the inputs:
d4 arrived correctly, the far end of the base resistor did not, X4 was correct, and G5's input was wrong. The
fault lay between those last two points, a missing breadboard wire. Each measurement halved the search space.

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

## What this project demonstrates

- Digital logic built from transistor-level analog behaviour, including the cases where it is not ideal
  (weak logic levels, loading between stages)
- Exhaustive hardware verification against a software reference model, the same idea as an FPGA testbench
  or a production-test fixture
- Systematic fault-finding: measuring logic levels against thresholds and half-splitting a signal chain
