## The idea

A **hidden Markov model** (HMM) has hidden states that change from step to step according to
transition probabilities, and at each step the current state shows a symbol according to its
emission probabilities. The Viterbi algorithm decodes the states when the model is known.
**Baum-Welch** learns the model itself (start, transition and emission probabilities) from
the observations alone. It is expectation-maximisation, and each round has two halves:

1. **Expectation.** With the current model, compute how likely each state was at each step,
   and how likely each move between states was:
   - the **forward** table α[s][t] is the probability of the first t + 1 observations with the
     model in state s at step t;
   - the **backward** table β[s][t] is the probability of the remaining observations, given
     state s at step t;
   - α[s][t] β[s][t] / P(observations) is the probability of being in s at step t, and a
     similar product gives the probability of moving from r to s between steps t and t + 1.

   Adding these up gives the **expected counts**: how often each state started the sequence,
   moved to each state, and showed each symbol.
2. **Maximisation.** Divide each group of counts by its total to get the new probabilities.
   This is exactly how the model would be estimated if the states were visible, only with
   expected counts in place of real ones.

On screen the model table holds one row per state: start probability, transitions ("to …")
and emissions ("shows …"). In the first two rounds the forward table fills from left to
right, the backward table from right to left, then the expected counts, then the new model.
After that only the log-likelihood log P(observations) is shown, one point per round, and the
final model and forward table appear at the end. The forward table's last column adds up to
P(observations).

## Why it works

EM never lowers the likelihood. Each round chooses the model that maximises the expected
complete-data log-likelihood under the current state probabilities, and that expected value
is a lower bound on the true log-likelihood which touches it at the current model. Raising the
bound therefore raises the likelihood, or leaves it unchanged at a fixed point. The chart
should rise every round and level off.

**Hot and cold days from ice creams eaten.** Eisner's classic example: a sequence of daily
ice-cream counts (1, 2 or 3) and two hidden kinds of weather. The start guess differs only
slightly between the states (Hot shows 3 with 0.5, Cold with 0.2). The log-likelihood rises
from −12.99 to −11.63 over 20 rounds. The learned model has clear weather: Hot shows 3 with
0.73 and almost never shows 1 (0.0000004), Cold shows 1 with 0.74, each kind of
day stays the same with about 0.77, and the sequence starts Hot (start 1.0, as it begins with a 3).

**A fair and a loaded coin from twelve tosses.** The tosses are H T T H T, then six heads,
then T. Starting from "Loaded shows heads 0.6", the model learns a Fair state used at the
start (heads 0.52) and a Loaded state for the run of heads (heads 0.77) that is almost never
left (0.94). The log-likelihood only rises from −7.97 to −7.46: with twelve tosses and five
free parameters the data say little, and a different start would find a different story.

**Two identical states never come apart.** Both states start with the same transitions and
emissions. Every computation then treats them the same, so they stay identical forever. After
one round both emissions become the plain symbol frequencies (1: 4/12, 2: 3/12, 3: 5/12), the
log-likelihood moves from −13.30 to −12.93, and then stays flat for good. This is a fixed
point of EM, but not the best model. Starting values must break the symmetry.

## Cost

| Step | Cost |
|---|---|
| Forward or backward table | O(T N²) |
| Expected counts | O(T N² + T N) |
| Re-estimation | O(N² + N M) |
| One round | O(T N²) |
| Memory | O(T N) |

T is the length of the sequence, N the number of states and M the number of symbols. The
number of rounds is not bounded in advance; training stops when the likelihood stops rising.

## Pitfalls

- **Underflow.** α and β are products of many probabilities and fall below the smallest
  floating-point number for sequences of a few hundred steps (here they are already around
  10⁻⁵ after twelve). Real implementations rescale each column to sum to 1 and keep the scale
  factors, or work in logarithms.
- **Local maxima.** EM climbs to the nearest fixed point. Run it from several starting models
  and keep the best, or start from a sensible guess.
- **Symmetric starts and zeros.** Identical states stay identical (the third input), and a
  probability that is exactly 0 stays 0 forever, since its expected count is 0.
- **Overfitting.** With little data the model learns the sequence rather than the process; an
  emission seen zero times gets probability 0. Adding pseudo-counts to the expected counts
  smooths this.
- **Labels mean nothing.** The learned states can come out in either order; "Hot" is just the
  name of the first row.

## In practice

Leonard Baum and colleagues developed the algorithm around 1970; Dempster, Laird and Rubin
later (1977) presented it as an instance of the general EM algorithm. It trained the acoustic
models of speech recognisers for decades, until neural networks took over. It is still used
to train profile HMMs for protein and DNA families from sequences that have not been aligned
(HMMER builds its profiles from an alignment instead), gene finders, part-of-speech
taggers without labelled data, and regime-switching models in finance; hmmlearn provides it
in Python.
