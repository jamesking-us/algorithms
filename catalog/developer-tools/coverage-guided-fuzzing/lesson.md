## The idea

**Fuzzing** means running a program on a great many generated inputs and waiting for a crash.
Purely random inputs rarely get far. A parser that starts by checking a header rejects nearly
all of them at its first comparison, and the code behind that comparison is never run.

**Coverage-guided** fuzzing adds one piece of feedback. The program is instrumented so that
after each run the fuzzer knows which branches were taken. The fuzzer keeps a **corpus** of
interesting inputs. Each run it picks one, changes it slightly (a **mutation**), and runs
the result. If the run reached a branch that no earlier run reached, the mutated input joins
the corpus. If not, it is thrown away. An input that got one step further becomes a starting
point for the next step, so the corpus climbs into the program one branch at a time.

The `input` strip is the input being run; in the runs shown in full, the byte just mutated is
marked. The `coverage` table has one column per check in the program under test and records the
number of the first run that got past it. The `corpus` table lists the inputs kept so far, with
the bytes that pass a check marked, and the run that produced each. Most runs find nothing, so
after the first five the trace shows only the runs that reach something new; the `runs` counter
jumps accordingly.

The loop is the real mechanism. The program under test is a stand-in: a chain of checks, each
comparing some bytes of the input with a constant and reached only if the one before passed,
with a "bug" behind the last. Coverage is simply how many checks passed, where a real fuzzer
records thousands of branches in compiled code. The alphabet has six letters where a real
byte has 256 values, and the parent is picked uniformly from the corpus.

## Why it works

Guessing four specific bytes at once succeeds once in 6⁴ = 1,296 tries with this alphabet,
and once in about four thousand million with real bytes. Guessing one byte, given an input
that already has the earlier ones right, is a matter of hitting the right position and the
right value: 1 in 24 here. Coverage is what tells the fuzzer that a partial success happened,
so that it can be kept. The cost of nested checks becomes a sum, not a product.

- **guided**: four one-byte checks, starting from `....`. The corpus grows to five inputs,
  each one byte closer, and run 271 reaches the bug.
- **blind**: the same target, seed and budget, but nothing is ever added to the corpus, so
  every run is one mutation of `....`. Some runs pass the first check, and that is as far as
  one change can get: 400 runs and the second check never passes.
- **magic-number**: the second check compares three bytes with `afe` at once. An input with
  one or two of them right takes exactly the same branches as an input with none, so
  coverage gives no hint and nothing is kept. Guidance is stuck too.
- **magic-number-with-dictionary**: the fuzzer is also given a short list of constants, and
  half of its mutations write a whole word from the list at a random position. One mutation
  can now pass the three-byte check, and run 183 reaches the bug.

## Cost

Each run costs one execution of the program, so fuzzers are built to make that as cheap as
possible. For a one-byte check the expected number of runs is about positions × values ×
corpus size, since the right parent, position and value must all be picked. The numbers
on screen are for one seed. The fuzzer is random: other seeds reach the bug in **guided**
sooner or later, and some do not reach it within 400 runs. Nothing here is a measurement of
a real fuzzer.

## Pitfalls

- **Coverage only rewards what it can see.** A comparison of several bytes at once, a
  checksum, or a hash of the input looks like one branch that never flips, as in
  **magic-number**. Dictionaries, splitting wide comparisons into byte-sized ones, and
  logging the operands of comparisons are the usual remedies.
- **The blind run here is weaker than blind fuzzing can be.** It mutates one byte of a fixed
  input, so it can never pass two checks. A blind fuzzer that drew every byte afresh would
  pass all four once in 1,296 runs on average. The comparison shows what feedback adds, not
  a fair race.
- **No crash is not proof.** The fuzzer only reports what it reached in the time it had.
- **It finds only what the program reports.** A wrong answer that does not crash goes
  unnoticed unless something checks it: an assertion, a memory checker, or a comparison
  with a second implementation.
- **The corpus is worth keeping.** It is the accumulated progress. Starting again from
  nothing repeats all of the work.

## In practice

Coverage-guided fuzzers became standard in the mid-2010s and have found a very large number
of bugs in parsers, decoders and network code, which take untrusted bytes and have deeply
nested checks. The harness is small: a function that takes a byte string and calls the code
under test. A coding agent that writes or changes a parser can write that harness as well,
run the fuzzer for a fixed time as one of its checks, and turn every crashing input into a
regression test. Crashing inputs are usually long and noisy, so the next step is to reduce
them, which is delta debugging.
