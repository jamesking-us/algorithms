## The idea

In an ordinary transformer layer every token passes through the same feed-forward
network. A mixture-of-experts layer has several such networks, the **experts**, and sends
each token to only a few of them. The model can then hold many more parameters than it
uses for any one token.

Who goes where is decided by a small **gate** (also called a router).

1. The gate gives every token one score per expert.
2. Each token is sent to its **top two** experts. The others do no work for this token.
3. The two scores are turned into weights with a softmax over those two only, so they add
   up to 1. The layer's output for the token is the two experts' outputs mixed by these
   weights.

There is a catch. Nothing forces the gate to use all the experts. If it favours one, that
expert does most of the work and the others are wasted. One remedy, shown here, is a
**capacity** limit: an expert accepts only so many tokens, and a token that finds its
choice full moves on to its next one.

What is real and what is a stand-in: the routing is the real mechanism (top two, weights
over the chosen two, capacity with overflow). The gate scores are written by hand in the
input; in a model they come from a small learned layer applied to the token's vector. The
experts themselves are not run, so no output is computed, only who would compute it. The
numbers are illustrative. A token is a whitespace-separated word.

On screen the *gate scores* table has one row per token and one column per expert. A
token's chosen experts are marked in its row; an expert that was full is marked
differently, and so is a choice taken only because of an overflow. *weights in percent*
shows the two renormalised weights of each token. The bar chart *tokens per expert* is the
load: it grows by one each time a token is assigned.

## Why it works

Take the first token of **A gate that spreads the tokens: every expert gets its share**.
Its scores are 3, 1, 0 and 2. The two highest are expert 1 and expert 4, and
e³ / (e³ + e²) = 0.73, so the weights are 73% and 27%. Only the difference between the two
scores matters: scores 5 and 2 give 95% and 5%, scores 4 and 3 give 73% and 27%. In this
input the favourites differ from token to token, and the load ends at four tokens for each
of the four experts: 16 token-expert pairs, evenly split.

**A collapsed gate: every token goes to expert 1** uses a gate that scores expert 1 at 4
or 5 for every token. Expert 1 receives all eight tokens, each with at least 73% of the
weight. The other three share the eight second places, 3, 3 and 2. The layer still
computes something, but three quarters of its parameters barely contribute, and in
training they would barely learn, because an expert only receives gradient from tokens
routed to it. This is why the collapse feeds itself.

**The same gate with room for four tokens per expert: the overflow moves on** adds the
limit. The first four tokens fill expert 1. From the fifth token on, expert 1 is marked as
full and each token takes its second and third choices. Four tokens are moved, and the
load ends at 4, 4, 4, 4. The weights of a moved token are computed over the experts it
actually got: "a" gets 73% and 27% from experts 3 and 2.

**Room for three tokens per expert: some places stay empty** shows the limit set too low:
12 places for 16 token-expert pairs. Later tokens find more and more experts full. Two
tokens end with a single expert at 100%, and the last token gets none; four places are
left unfilled. In a real model such a token skips the experts and continues with what it
had, which is safe but loses the layer's contribution.

Tokens are served in order here, so early tokens get their first choice and late ones get
what is left. That is a property of this simple rule, not of the idea.

## Cost

| Measure | Dense layer with E experts' worth of parameters | Mixture of experts, top k |
|---|---|---|
| Gate | none | O(n · E) scores for n tokens |
| Choosing the top k | none | O(E) per token for small k |
| Expert work | O(n · E) expert passes | O(n · k) expert passes |
| Parameters held in memory | E experts | E experts |

The saving is in computation, not in memory: every expert must be loaded although each
token uses k of them. Uneven load also costs time, because the tokens of the busiest
expert have to be processed together.

## Pitfalls

- **Hand-written gate scores.** The inputs were made to be even, collapsed, or just over a
  limit. Real gates fall between these, and the loads here are illustrative.
- **Capacity is one remedy among several.** Training usually adds a loss term that rewards
  even use of the experts, and often noise on the gate scores. A hard limit with overflow,
  as shown, is a simpler mechanism and can be combined with those.
- **Order dependence.** With a limit, which tokens overflow depends on the order in which
  they are served. Results can then depend on what else is in the batch.
- **Dropped tokens.** A limit that is too tight leaves tokens with fewer experts than
  intended, or none. The last input shows it. This is quiet: nothing fails, quality drops.
- **Experts are not specialists by topic.** The name suggests one expert for law and one
  for cooking. What trained experts respond to is usually much lower-level, and often has
  no simple description.
- **Top-k is not differentiable.** The choice of experts is a hard decision; the gate
  learns only through the weights of the experts that were chosen.

## In practice

Mixture-of-experts layers are used in several large language models to raise the number of
parameters without raising the cost per token in proportion, typically with tens of
experts or more per layer and two or a few active per token. They make serving harder:
all experts must sit in memory, the load on each varies from batch to batch, and when the
experts are spread over several devices each token's data has to travel to the devices of
its experts and back. Keeping the load even is therefore both a training concern and an
operational one.
