## The idea

Can a text be marked as machine-written without changing what it says, in a way a program
can check later? One family of methods hides a statistical signal in the *choice of
tokens*.

**When writing.** Before each token is chosen, hash the token before it together with a
secret key. The hash splits the vocabulary into a **green list** and a red list, about
half each, and the split is different after every token. Add a bonus, the **bias**, to the
scores of the green tokens, then choose as usual. Where several tokens are about equally
good the green one now wins; where one token is clearly best it still wins, green or not.

**When checking.** The detector needs the key and the text, not the model. It recomputes
each position's green list from the token before it and counts how many tokens are green.
Text written without the key lands on green about half the time. Text written with the
bias lands on green far more often. The count is turned into a **z-score**: how many
standard deviations it lies above what chance would give,

z = (greens − T / 2) / √(T / 4) for T tokens and a green half.

A z above a threshold means "watermarked".

What is real and what is a stand-in: there is no language model here. The "model" is a
table of made-up scores, one column per step, over a vocabulary of twelve words, and the
top-scoring token is taken at every step. The green lists, the bias, the count and the
z-score are the real mechanism. The hash is a simple public one (32-bit FNV-1a) of the
key, the previous token and the candidate; a real scheme uses a keyed cryptographic
function. A token is a whitespace-separated word. Twenty tokens and a threshold of 4 are
toy numbers, chosen so the whole run fits on screen.

On screen the *scores* table has one row per word and one column per step. In each column
the green words are marked, and the chosen word is marked as a green or a red choice. The
*text* table shows the words written and, once the detector runs, the running count of
green tokens under each. The chart *detector* draws the z-score as the detector reads the
text, with the threshold as a level line.

## Why it works

In **Watermarked text: 19 of 20 tokens are green** the bias is 3. At eight of the twenty
steps the bonus changes which token wins; at the others the model's favourite was green
already. At one step the favourite is red and no green word is within 3 points of it, so
the red word is written: the watermark gives way where the model is sure. The detector
counts 19 green tokens out of 20. Chance would give 10, the standard deviation is
√5 ≈ 2.24, and z = 9 / 2.24 = 4.02, just at the threshold of 4.

**The same model without the bias: about half are green** writes with bias 0. The
detector applies the same green lists and finds 11 of 20: z = 0.45. This is what any text
written without the key looks like, whoever or whatever wrote it. The detector's error
rate on such text is the chance of a fair coin giving that many heads, which is what the
threshold controls: about 3 in 100 000 for z ≥ 4.

**Six tokens, all of them green: still too short to tell** shows the limit that matters
most. All six tokens are green, the best possible result, and z is only 2.45, because six
heads in a row is not rare (1 in 64). The z-score of a fully green text grows as √T. No
detector can be confident on a short text.

**Five words swapped afterwards: the signal fades** takes the watermarked text and
replaces five words, as an editor or a paraphrasing tool might. A replaced word is green
only by chance, and so is the word after it, because its green list was computed from the
word that is now gone. The count falls from 19 to 14 and z to 1.79, below the threshold.
The mark survives light editing of a long text and does not survive rewriting.

## Cost

| Measure | Cost |
|---|---|
| Writing, per token | one hash per candidate token: O(V) for a vocabulary of V, on top of computing the scores |
| Detecting | one hash per token of the text: O(T) |
| Memory | O(1) for the detector: a count |
| Tokens needed for z ≥ 4 when a fraction g of tokens is green | 16 · 0.25 / (g − 0.5)², for example 64 tokens at g = 0.75 |
| Quality | lower wherever the bonus overrides the model's favourite |

The detector does not run the model, which is what makes checking cheap enough to do at
scale. It does need the key.

## Pitfalls

- **Toy scale.** Twelve words, twenty tokens, scripted scores. Real detection needs a few
  hundred tokens for comfortable margins, and the numbers here are illustrative.
- **A missing mark proves nothing.** Short texts, edited texts, and text from a system
  that does not watermark all score low. "No watermark detected" is not "written by a
  person".
- **A found mark is a probability.** The threshold sets a false-positive rate, not a
  certainty, and the rate applies per text checked. Checking millions of texts at z ≥ 4
  flags some innocent ones.
- **Predictable text cannot carry a mark.** When one token is far ahead, as in code,
  formulas or quotations, the bonus changes nothing. Raising the bias to force green
  tokens damages the text.
- **Paraphrasing removes it.** Rewording by hand, translating there and back, or passing
  the text through another model breaks the token pairs the detector relies on.
- **The key must stay secret.** Anyone who knows the green lists can write green text on
  purpose, or avoid them. A public, unkeyed hash like the one here is for illustration.
- **Repeated text is counted repeatedly.** The same pair of tokens gives the same verdict
  every time it occurs; careful detectors count each distinct pair once.

## In practice

Green-list watermarks of this kind have been published and tested by several research
groups and are offered by some providers of language models; other schemes hide the signal
in how the random choice is made, so that the distribution of the text is not shifted at
all. Detection services built on them report a score or a confidence, not a yes or no.
They are one input among several for questions of provenance, alongside records kept by
the provider and metadata attached to the content, and they share the limits shown here:
short, edited or highly predictable text gives no reliable answer.
