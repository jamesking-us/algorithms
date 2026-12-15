## The idea

At every step a language model produces one **score** per token in its vocabulary (the
scores are often called logits). Turning the scores into one chosen token takes three
small operations, and each has a setting that users of language models meet by name.

1. **Temperature.** The scores are divided by a temperature T and passed through a
   softmax: p_i = e^(s_i / T) / (e^(s_1 / T) + … + e^(s_V / T)). T = 1 leaves the model's
   probabilities as they are, T below 1 sharpens them towards the top token, T above 1
   flattens them. At T = 0 the top token is simply taken.
2. **Cut-offs.** *Top-k* keeps only the k most likely tokens. *Top-p* (nucleus sampling)
   keeps the smallest set of most likely tokens whose probabilities add up to at least p.
   What is kept is scaled to add up to 1 again.
3. **The draw.** A random number between 0 and 1 picks a token in proportion to its
   probability.

Because of the draw, the same prompt can give different outputs on different runs. This
is the **non-determinism** of language models, and the **temperature** is the main control
over how much of it there is.

What is real and what is a stand-in: the six scores in the *scores* table are written into
the input by hand, as the scores a model might give for the word after "The sky is". No
model computes them. Everything after the scores (the softmax, both cut-offs, the draws)
is the real mechanism. The random numbers come from a seeded generator, so a replay shows
the same draws; a real service normally does not fix the seed.

On screen each row added under the scores is one distribution, and the chart draws the
same numbers as the outline of a bar chart, one bar per token. The outline marked *Sampled
from* is the distribution the draws use. Every draw highlights its token on the chart and
adds to the *times drawn* row; the *outputs* table lists the ten results in order.

## Why it works

Dividing by T before the softmax changes ratios, not order: p_i / p_j = e^((s_i − s_j) / T).
A gap of one point between two scores means a ratio of e ≈ 2.7 at T = 1, of e² ≈ 7.4 at
T = 0.5 and of only √e ≈ 1.6 at T = 2. As T falls towards 0 every ratio grows without
bound and the top token takes everything; as T grows every ratio tends to 1 and the
distribution tends to uniform. The three outlines drawn first in every input show this for
T = 0.5, 1 and 2: the top token "blue" has probability 0.83, 0.56 and 0.36.

All four inputs use the same seed, so they see the same ten random numbers; only the
distribution differs. In **Temperature 1: mostly the favourite, sometimes another** the
draws give blue seven times, grey twice and clear once. **Temperature 0.1: the same token
every time** gives blue ten times: its probability is above 0.9999. **Temperature 2: the
unlikely tail gets drawn** gives five different tokens, among them "falling", which had
probability 0.017 at T = 1 and has 0.063 here.

The cut-offs remove the tail before it can be drawn. In **Temperature 2 with top-k 4 and
top-p 0.8: the tail is cut off first** top-k keeps four tokens; of those, the first two
add up to 0.66, which is short of 0.8, and the third brings the total to 0.85, so top-p
keeps three. The draws now give only blue, clear and grey. Top-k keeps a fixed number of
tokens whatever their probabilities; top-p keeps few tokens when the model is confident
and many when it is not.

## Cost

| Measure | Cost |
|---|---|
| Softmax with temperature | O(V) for a vocabulary of V tokens |
| Top-k | O(V log k) with a heap |
| Top-p | O(V log V): the tokens must be ranked |
| One draw | O(V), or O(log V) on cumulative sums |
| Memory | O(V) |

All of this is paid once per generated token and is small beside computing the scores.

## Pitfalls

- **Low temperature is repeatable, not correct.** T near 0 always returns the model's
  favourite token. If the favourite is wrong, it is wrong every time.
- **T = 0 is a special case.** The formula divides by T, so implementations take the top
  token directly. Even then, identical outputs across machines are not guaranteed: equal
  scores must be broken somehow, and floating-point sums can differ between hardware.
- **Order of operations.** Here temperature is applied first, then top-k, then top-p.
  Libraries differ, and the result differs with the order: a cut-off applied before a high
  temperature removes tokens that the temperature would otherwise have promoted.
- **Six tokens are not a vocabulary.** With tens of thousands of tokens the tail is made of
  very many very unlikely tokens whose probabilities add up to something noticeable. That
  is the tail the cut-offs exist for; the six scores here only illustrate the arithmetic.
- **One run proves little.** A prompt that worked once at a temperature above 0 may fail on
  the next run. Measuring a prompt or a system built on a model takes repeated trials.

## In practice

Model interfaces expose these settings as temperature, top-p and sometimes top-k. Low
temperatures are usual for extraction, classification and code, where repeatability
matters; higher ones for brainstorming and varied text. Some systems fix the settings or
ignore them. Because outputs vary between runs, anything built on generated text is
tested statistically (many runs per case) and checked by code or by a reviewer rather
than trusted on one sample.
