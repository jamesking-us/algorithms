## The idea

A processor with several functional units can run several instructions at once, but only if it can
tell which instructions depend on which. **Tomasulo's algorithm** works this out in hardware, as the
program runs. Instructions are **issued** in program order, at most one a cycle, but each **executes**
as soon as its operands are ready, whatever is ahead of it, and **writes** its result when done.

On screen are the three tables of the original design:

- `instructions`: the program, and the cycle in which each instruction issued, executed (first to
  last cycle) and wrote its result.
- `stations`: the **reservation stations**, three or two for adds and subtracts (Add1, ...) and two
  for multiplies and divides (Mult1, ...). A station holds one issued instruction, and for each operand
  either its value (`Vj`, `Vk`) or the **tag** of the station that will produce it (`Qj`, `Qk`).
  `left` counts the cycles of execution still to go: 2 for ADD and SUB, 4 for MUL, 8 for DIV.
- `registers`: the value of each register, and in `waiting for` the station that will write it next.

A finished result goes out on the **common data bus**, one per cycle (the `common data bus` variable).
Every station waiting for that tag copies the value, and so does the register whose `waiting for` still
names it. The model is the real algorithm with a toy machine: eight registers, a few stations, integer
arithmetic, no memory instructions, no branches, and a whole cycle for each stage.

## Why it works

There are three kinds of dependence between instructions, and only one is real:

- **read after write** (true dependence): an instruction needs a value another computes. It must
  wait, and the tag makes it wait for exactly that value.
- **write after read**: a later instruction overwrites a register an earlier one has yet to read.
- **write after write**: two instructions write the same register, and the later must win.

The last two exist only because there are few register names. Issue **renames** them away. An issued
instruction copies each operand's value at once, or the tag of its producer, so a later overwrite of the
register cannot touch it. And the register table remembers only the **last** writer, so an older result
arriving late updates the waiting stations but never the register.

- **renaming**: a divide takes 8 cycles and the add after it needs its result. Meanwhile the SUB
  overwrites F5, which that add reads: the add already holds F5's value, so the SUB goes ahead (write
  after read). The MUL then takes over F4 from the waiting add; when the add's result finally appears,
  it goes only to stations that wait for it, not into F4 (write after write). 13 cycles, against 28 one
  instruction at a time.
- **independent**: four instructions with no dependences overlap almost completely: 8 cycles, not 18.
- **chain**: each instruction needs the one before. Nothing can overlap but issue: 15 cycles, barely
  better than 18. Renaming cannot remove a true dependence.
- **long-divide**: two adds wait for a divide and fill both add stations. The fourth instruction is an
  independent add, but there is no free station, so it cannot issue, and because issue is in order the
  multiply behind it waits too: 19 cycles.

## Cost

Per cycle, the hardware issues at most one instruction, starts every ready station, and broadcasts one
result that every station and register compares against its tags at once. That broadcast is the
expensive part: every station must watch the bus, so the comparators grow with stations times buses,
which limits how many stations a design can afford. The simulation does O(stations + registers) work per
cycle.

The speed-up is bounded by the true dependences and the latencies (**chain**), by the number of
stations (**long-divide**), and by the one common data bus: two results finishing in the same cycle
must take turns.

## Pitfalls

- **Renaming removes only false dependences.** A chain of true dependences still runs one at a time.
- **In-order issue means one full station type stalls everything** behind it, even unrelated work.
- **No precise exceptions.** Instructions here finish out of order, so if one faulted, later ones might
  already have changed registers. Real processors add a **reorder buffer** that holds results and
  commits them in program order; this topic leaves it out.
- **Memory is harder.** Loads and stores also have hazards through memory addresses, which are known
  only at run time; the toy machine has no memory instructions.
- **Cycle counts are the model's.** One cycle per stage and these latencies are a classroom choice, not
  measurements of any processor.

## In practice

Robert Tomasulo designed the algorithm for the floating-point unit of a large mainframe in 1967. It
fell out of use for decades and returned in the 1990s as the core of almost every out-of-order
processor: today's designs rename onto a large physical register file instead of station tags, keep a
reorder buffer of a few hundred instructions, issue several instructions per cycle and have several
result buses. Out-of-order execution works hand in hand with branch prediction, which keeps the
instruction supply flowing: see **Branch predictor**.
