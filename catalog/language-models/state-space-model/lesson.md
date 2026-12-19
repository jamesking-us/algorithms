## The idea

Attention keeps every earlier token's key and value and reads all of them for every new
token. A **state-space model** keeps a fixed-size **state** instead and updates it once per
token:

  h ← a · h + b · x

where x is the token's input, **a** (between 0 and 1) says how much of the old state to
keep, and **b** says how much of the new input to write. The state is all the model
remembers: whatever was not written into h, or has decayed out of it, is gone. Each token
costs the same small amount of work, however long the sequence.

With fixed a and b every channel forgets at its own steady pace: after k tokens, an input
counts a^k times. A **selective** state-space model computes a and b from the token itself,
through gates (a sigmoid of a weighted sum of the token's features). A token that matters
can open the write gate and close the keep gate, replacing the state; an ordinary token can
leave the state almost untouched; a "forget" token can empty it.

What is real and what is a stand-in: the task is scripted. Tokens are digits; a starred
digit such as **\*7** is the value to remember, **x** means forget it, and **?** asks for
the value. Each channel is one number. The input x of the fixed channels is the starred
token's value and 0 for any other token, and the gate weights of the selective channel are
set by hand. A real layer learns these projections and runs thousands of channels; the
recurrence and the gating here are the real computation.

On screen the strip *tokens* shows the sequence (stars and wipes marked) with a pointer
at the current token. The table *state* has a row per channel with its keep a, write b and
state h; the chart *memory* draws every channel's h after each token against the value to
recall. In two inputs a second chart, *work per token*, counts multiply-adds.

## Why it works

**Fixed decays: each channel forgets at its own pace, whatever the tokens say** stores 7
at the second token and asks for it after eleven more. The channel with a = 0.5 halves
the stored value at every token and answers 0.01; a = 0.9 answers 2.44. Only a = 1, which
never forgets, answers 7. But a channel that never forgets cannot overwrite either:

**Selective gates: a marked value is written, kept, then wiped on command** stars three
values and then wipes them. The fixed channel with a = 1 answers 15, the sum of all three
stars; a = 0.9 answers 7.12, a blur of the last two. The selective channel's gates react
to each token: on a star, b ≈ 1 and a ≈ 0, so the state becomes the new value; on an
ordinary digit, a ≈ 1 and b ≈ 0, so the state is kept; on the wipe, a ≈ 0 and b ≈ 0, so the
state empties. It answers 0, which is right: the value was wiped.

**State against attention: both recall the value; attention pays for every token it looks
back over** adds causal attention, which scores starred tokens high and mixes the values.
Attention answers 7 exactly; the selective channel answers 6.99. The cost chart shows the
difference: the state does the same 4 multiply-adds per token (two channels, two each),
while attention's work grows with every token because it reads every key so far.

**A long sequence: the state's cost stays flat while attention's grows with every token**
runs forty tokens. The selective channel still answers 5.98 for a starred 6: each
ordinary token leaks a tiny bit (a is 0.9997, not 1). Attention gets 6 but has had to keep
40 keys and values; the state kept one number.

## Cost

| Measure | Attention | State-space recurrence |
|---|---|---|
| Work for token t | O(t): one score and one mix per earlier token | O(state size), the same for every token |
| Memory while generating | every key and value: O(n) | the state: O(1) in n |
| Whole sequence of n | O(n²) | O(n) |
| Exact recall of any earlier token | yes | only what was written into the state |

With fixed a and b the recurrence is linear and the same at every step, so a whole
sequence can also be computed as one long convolution or a parallel scan, which is how
such models train fast. Selective gates break the convolution form but still allow a
parallel scan.

## Pitfalls

- **A fixed decay cannot be right for every gap.** Fast decay forgets what it should keep;
  no decay never forgets, so values pile up. That is the reason for the gates.
- **The state is a bottleneck.** Whatever was not written, or was overwritten, cannot be
  recovered. Attention can look up any earlier token; a state-space model can only answer
  from what its gates chose to keep. Tasks such as copying a long passage word for word
  expose this.
- **Leaks add up.** A keep gate of 0.9997 is not 1. Over thousands of tokens, small leaks
  and small writes of ordinary tokens blur the stored value.
- **Hand-set weights.** The gates here are written by hand for one task. A real model
  learns them from data, with many channels and a learned projection of each token.
- **The answer is a number, not a lookup.** "Right" here means within 0.5 of the target.

## In practice

State-space layers and their relatives, linear recurrent layers and gated linear
attention, are used in language models that must handle very long inputs or generate with
constant memory per step: the state replaces the key-value cache, so memory no longer grows
with the context. Many current designs are hybrids that interleave a few attention layers,
which give exact recall, with many recurrent layers, which give cheap long context. The
same recurrence is an old idea in signal processing and control, where h is the state of a
linear system. The topics on self-attention, the key-value cache and the paged KV cache
show the memory that a state replaces.
