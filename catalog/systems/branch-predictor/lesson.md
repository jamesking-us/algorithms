## The idea

A processor starts work on the next instructions long before the current one has finished. At a
conditional branch it does not yet know which way the program will go, so it **guesses**, carries on
down the guessed path, and throws that work away if the guess was wrong. A **branch predictor** is
the small table that makes the guess. It cannot see the future; it bets that a branch will do what
it did before.

The `outcomes` strip is the history of one small program: T where a branch was taken, N where it
was not, with `now` on the branch being predicted. Four predictors, the rows of the `predictors`
table, guess every branch and then learn its outcome:

- **always taken**: no memory at all. The baseline.
- **one-bit**: one bit per table entry, "what did this branch do last time?". A branch at address
  pc uses entry pc mod 4 (the `branch` variable shows which).
- **two-bit**: a counter from 0 to 3 per entry. Taken adds 1, not taken subtracts 1, stopping at the
  ends. It predicts taken when the counter is 2 or 3. It takes **two** surprises in a row to change
  its mind.
- **history**: four two-bit counters chosen not by the branch's address but by the last two
  outcomes, NN, NT, TN or TT. It learns "after this pattern, that usually follows".

The `misses` column counts wrong guesses, and the `accuracy` chart plots each predictor's
percentage right so far.

## Why it works

Branches are very repetitive. A loop's closing branch is taken every trip but the last; an error
check almost never fires. Remembering recent behaviour is therefore a good bet, and the differences
between the predictors are about **which** behaviour they can remember.

- **loop**: a loop of three trips, TTN, run seven times. Always-taken is wrong at each exit, 7
  times. One bit is wrong **twice** per loop: at the exit, and again on the first trip of the next
  loop, because the exit overwrote its only bit. That makes 14, worse than no memory. The two-bit
  counter is knocked from 3 to 2 by the exit and still says taken next time: one miss per loop, 8 in
  all. The history predictor learns that after TT comes N, and after it has warmed up it is right
  every time: 3 misses.
- **alternating**: T, N, T, N. The one-bit predictor always says what happened last time and is
  always wrong, 16 of 16. The two-bit counter starts on the boundary and steps back and forth across
  it, also wrong every time. History sees that N follows T and T follows N: 2 misses.
- **random**: taken at random three times in four. There is nothing to learn. Always-taken is wrong
  5 times in 24; every predictor with memory does worse, because it chases noise.
- **collision**: two branches, one always taken and one never, at addresses 1 and 5. Both use entry
  1, so each undoes the other's training, and the two address-indexed predictors are wrong all 16
  times. Alone, either branch would be predicted perfectly. This is **aliasing**.
- **longer-loop**: a loop of four trips, TTTN. Two outcomes of history cannot tell the second trip
  from the third: both are preceded by TT, and one is followed by T, the other by N. The history
  predictor is wrong 13 times in 20, the worst of the four. It needs three bits of history here.

## Cost

Each prediction is one table read and each update one small write: O(1), done in a fraction of a
clock cycle. The cost that matters is the **misprediction penalty**. The work started down the
wrong path is discarded and the pipeline refilled, which costs on the order of ten to twenty cycles
on current processors. A program with one hard-to-predict branch in its inner loop can run several
times slower than the same program with that branch made predictable.

Table space is the other cost. More entries mean fewer collisions; more history bits recognise
longer patterns but need exponentially more counters and take longer to train.

## Pitfalls

- **One bit is worse than it looks.** On loops it misses twice per loop where a fixed guess misses
  once. The second bit exists to ride out a single exception.
- **Aliasing.** Any finite table maps several branches to one entry. Real designs mix the address
  with the history to spread them out.
- **History too short or too long.** Two bits cannot learn a loop of four; very long histories
  learn slowly and dilute the table.
- **Data-dependent branches.** A comparison on unsorted data is the **random** input: no predictor
  helps. Sorting the data first, or replacing the branch with arithmetic or a conditional move,
  often does.
- **Reading the first few branches.** Every predictor needs warm-up; the chart's early points say
  little.

## In practice

Two-bit counters date from James Smith's 1981 study, and two-level history predictors from Yeh and
Patt in the early 1990s. Current processors combine several tables with different history lengths,
some of hundreds of bits, choose between them per branch, and keep separate predictors for loop
counts, return addresses and indirect jumps. They are right well over 95 times in 100 on typical
code.

The predictors on screen are the real mechanisms at toy size: four entries where a real table has
thousands, and two bits of history. The outcomes are produced by fixed patterns or a seeded random
choice, not by running a program, and no time is measured: the misses are counted, and the penalty
per miss is a property of a real pipeline that this model does not have. Predictors also matter
for security: code run down a mispredicted path leaves traces in the cache, which is the basis of
the Spectre family of attacks.
