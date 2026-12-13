# Logic Circuit Simulator

A gate-level digital logic simulator written in C++. You describe a circuit in a
plain-text **netlist** file, and the simulator parses it, validates it, and prints
the circuit's complete truth table.

No circuit logic is hardcoded. Adding a new circuit means writing a new text file,
not changing the source.

![Full adder: the netlist on the left, the gate-level circuit it describes on the right](images/fulladder_schematic.png)

Running that full adder produces its truth table:

```
  A  B  Cin  |  Sum  Carry
--------------------------
  0  0    0  |    0      0
  0  0    1  |    1      0
  0  1    0  |    1      0
  0  1    1  |    0      1
  1  0    0  |    1      0
  1  0    1  |    0      1
  1  1    0  |    0      1
  1  1    1  |    1      1
```

## Features

- **Netlist-driven** — circuits are defined in text files, separate from the engine
- **Seven primitive gates** — AND, OR, NOT, NAND, NOR, XOR, XNOR
- **Automatic truth tables** — all 2^n input combinations, generated and aligned
- **Netlist validation** with line-numbered errors:
  - undefined wires (used but never driven)
  - double-driven wires (two gates on one wire — a short circuit)
  - unknown gate types and malformed gate lines
  - outputs that no gate produces

## Build and run

Requires a C++ compiler (g++ or clang++). No external libraries.

```bash
g++ -o logic_simulator logic_simulator_v2.cpp
./logic_simulator full_adder.txt
```

## Netlist format

One statement per line. `#` starts a comment.

```
INPUTS  A B Cin          # primary inputs
XOR  s1  A B             # GATETYPE  output  input1 [input2]
NOT  n1  A               # NOT takes a single input
OUTPUTS Sum Carry        # wires to report in the truth table
```

Gates are evaluated in the order they appear, so every input wire must already be
an `INPUTS` name or the output of an earlier gate. The parser enforces this, which
is what lets the simulator evaluate gates in a single pass.

### Example — full adder

```
INPUTS A B Cin

XOR  s1    A   B
AND  c1    A   B

XOR  Sum   s1  Cin
AND  c2    s1  Cin

OR   Carry c1  c2

OUTPUTS Sum Carry
```

## Error reporting

A malformed netlist is rejected with the line number, the offending line, and what
was expected:

```
ERROR on line 2: XOR needs 2 input wires, found only 1 ('A')
  Your line: XOR Sum A
  Expected:  XOR  Sum  A  <input2>
```

```
ERROR on line 2: wire 'C' is used but never defined
  Your line: AND Y A C
  Add it to INPUTS, or make it the output of an earlier gate.
```

## Included circuits

| File | Circuit | Gates | Description |
|------|---------|-------|-------------|
| `full_adder.txt` | Full adder | 5 | Adds A + B + Cin, giving Sum and Carry |
| `mux2to1.txt` | 2-to-1 multiplexer | 4 | Selects D0 or D1 according to Sel |
| `comparator1.txt` | 1-bit comparator | 1 | Outputs 1 when A equals B |
| `comparator2.txt` | 2-bit comparator | 15 | Compares A and B, giving EQ, GT and LT |
| `ripple_adder4.txt` | 4-bit ripple-carry adder | 20 | Adds two 4-bit numbers plus a carry-in |

### 2-to-1 multiplexer

![Gate-level schematic of a 2-to-1 multiplexer built from one NOT, two AND gates and one OR gate](images/mux2to1_schematic.png)

### 2-bit comparator

The largest circuit in the set, at 15 gates. It compares two 2-bit numbers by
checking the high bits first and using the low bits only as a tiebreaker.

Across all 16 input states, exactly one of EQ, GT and LT is high — never two,
never none. That is a useful correctness check on the whole simulator:

![Truth table of the 2-bit comparator, showing exactly one of EQ, GT and LT high in each of the 16 input states](images/comparator_truth_table.png)

### 4-bit ripple-carry adder

Four full adders chained end to end: each stage's carry-out becomes the next
stage's carry-in. That chain is what "ripple" refers to, and it is also the
circuit's main weakness — stage 3 cannot settle until the carry has travelled
through all four stages.

![Block diagram of a 4-bit ripple-carry adder: four full-adder stages with the carry chaining from stage 0 to stage 3](images/ripple_adder4_schematic.png)

With 9 inputs its truth table has 512 rows. Every one of them was checked against
`A + B + Cin`, and all 512 agree. It is also the point where exhaustive truth
tables stop being practical, which is what motivates the test-vector mode on the
roadmap below.

## How it works

1. **Parse** — each line becomes a `Gate` struct (type, output wire, input wires),
   collected into a `Circuit` along with its input and output wire names.
2. **Validate** — as gates are read, a set of driven wires is maintained, so
   undefined and double-driven wires are caught at parse time, reported with the
   line number and the offending line.
3. **Simulate** — a `map<string,int>` holds every wire's value. The primary inputs
   are driven, then each gate is evaluated in order.
4. **Tabulate** — the simulator loops over all 2^n input combinations, running the
   circuit once per row and printing the requested outputs.

## Roadmap

- [x] 4-bit ripple-carry adder
- [ ] Run named test vectors instead of the full truth table
- [ ] Topological sort, so gate order in the netlist no longer matters
- [ ] Gate and propagation-delay counting
- [ ] Sequential logic (D flip-flops, clocked simulation)

## Why I built it

I'm a first-year ECE student, and I wanted to understand how digital design tools
actually work rather than only drawing truth tables by hand. Separating the circuit
description from the simulation engine turned out to be the central idea — it's the
same split real EDA tools use, and building it made the reason obvious.
