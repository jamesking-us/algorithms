## The idea

A large language model writes one token per pass, and each pass is slow. But a model that
is given a text computes, in one pass, what it would write after *every* position of that
text, not only after the last. Normally all but the last of those answers are thrown away.
Speculative decoding puts them to use.

1. A small, fast **draft** model guesses the next k tokens, one cheap pass each.
2. The large **target** model reads the text plus the k guesses in **one** pass. That pass
   gives the target's own choice after the text and after each guess.
3. The guesses are compared with the target's choices from left to right. The longest run
   that agrees is kept. At the first disagreement the target's own token is used and the
   remaining guesses are thrown away. If all k agree, the target's choice after the last
   guess is a (k + 1)-th token for free.
4. Repeat from the new end of the text.

Every token that is kept is one the target would have written itself, so the text is
exactly the target's text. Only the number of target passes changes: between one per
k + 1 tokens, when the draft is always right, and one per token, when it never is.

What is real and what is a stand-in: no model runs here. Both "models" are lookup tables
written in the input. The target's table is keyed by up to the last four tokens, the
draft's by the last token only, which is why the draft is sometimes wrong. A "pass" is a
unit of counting: one lookup round counts as one pass, as one forward pass would in a real
model. The control flow (draft, verify, keep the agreed run, correct, repeat) is the real
mechanism. A token is a whitespace-separated word, and *<end>* marks the end of the text.

On screen the *rounds* table gets two rows per round: the draft's guesses, then the
target's choices beneath them. Guesses the target agrees with and guesses thrown away are
coloured differently, and the target's own token is marked. The *output* row collects the
text; its colours say which tokens came from the draft. The chart draws target passes
against tokens written: plain decoding is the diagonal, speculative decoding is the line
below it.

## Why it works

The target's choice at a position depends only on the tokens before that position. As
long as every guess so far equals the target's choice, the text in front of the next guess
is exactly what the target would have produced, so its answer there is valid. After the
first wrong guess the following positions were computed on a text the target would not
have written; they must be discarded, and they are. This is the same argument as for the
causal mask and the key-value cache.

In **A draft that mostly agrees: 12 tokens in 4 target passes** k is 4. Round 1: the draft
guesses "sat on the mat", the target agrees with all four and adds "and", five tokens for
one target pass. Round 2: the draft says "the mat" again, because it only looks at the
last word; the target, which sees "and the", says "dog". One guess is kept, three are
thrown away, and the target's "dog" is written. After four rounds the 12 tokens are done
in 4 target passes where plain decoding needs 13 (12 tokens and the pass that says stop).
With the costs in the input, 10 per target pass and 1 per draft pass, that is 54 against
130.

**A draft that rarely agrees: almost a pass per token, and the guesses cost extra** uses a
draft that is wrong most of the time, and stops after eight tokens to keep the table
short. The text is still the target's, but it takes 7 target passes where plain decoding
takes 8, and 26 draft passes, 24 of whose guesses are thrown away: a cost of 96 against
80. Speculation never makes the text worse; a bad draft makes it slower.

The other two inputs change k for the good draft. **One guess per round: at best two
tokens per target pass** needs 7 target passes. **Eight guesses per round: longer runs,
more thrown away** needs 3, at the price of 18 draft passes and 7 discarded guesses. A
larger k pays off only while the draft's runs of agreement are long.

Here "agrees" means "is the same token", which is right when the target always takes its
top-scoring token. Real systems usually sample, and they use a **probabilistic acceptance
rule** instead: a guess x that the draft drew with probability q(x) is accepted with
probability min(1, p(x) / q(x)), where p is the target's probability, and on a rejection
the replacement is drawn from the part of p that q did not cover (p − q where that is
positive, rescaled). With this rule the output has exactly the target's distribution, the
same guarantee as here, for sampled text.

## Cost

| Measure | Cost |
|---|---|
| Target passes for n tokens | between n / (k + 1) and n |
| Draft passes | up to k per round |
| Tokens per round when each guess is right with probability a | (1 − a^(k+1)) / (1 − a) on average |
| Work in one target pass | k + 1 positions instead of 1, done in parallel |
| Extra memory | the k guesses, and the draft model itself |

The saving is in elapsed time, not in arithmetic: a verification pass does more work than
a plain pass, but hardware does that work side by side. The method wins when the draft is
much cheaper than the target and agrees often. The costs of 10 and 1 are illustrative.

## Pitfalls

- **Scripted models.** The two lookup tables were written to agree in some places and
  differ in others. Pass counts and costs here are illustrative, not measurements.
- **Greedy agreement is the simple case.** Comparing tokens for equality is only correct
  when the target takes its top token. With sampling, the acceptance rule above is needed;
  accepting "close enough" guesses changes the output distribution.
- **A bad draft costs more than no draft.** The second input shows it. Systems measure the
  acceptance rate and lower k, or turn speculation off, when it falls.
- **A pass is not a fixed cost.** Checking k guesses is one pass, but a wider one. On
  hardware that is already full, the extra positions are not free.
- **Guesses after a wrong one are worthless.** They were computed on the wrong text. It is
  tempting to keep the ones that happen to match later; that is not valid.
- **The draft must share the vocabulary.** Guesses are compared token by token, so both
  models must split text into the same tokens.

## In practice

Speculative decoding is used in inference servers to cut the latency of large models,
typically with a much smaller model of the same family as the draft and k around four to
ten. Variants replace the draft model with something cheaper still: the early layers of
the target itself, or text that is likely to be repeated, such as the file being edited in
a code assistant, where long runs of the output are copies of the input. All of them rest
on the same two facts shown here: one pass scores many positions, and a guess is safe to
keep exactly when the target would have made it.
