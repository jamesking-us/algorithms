## The idea

Programs that call a language model usually want its answer in a fixed format, most often
JSON with given fields, because the next thing to read the answer is a parser. A model
that is only asked for the format nearly always complies, and now and then does not: a
string where a number belongs, a trailing comma, a missing brace. **Constrained decoding**
removes the "now and then". It is the mechanism behind **structured outputs**.

The format is compiled into a state machine: each state is a place in the format, each
arrow says which kind of token may come next and where it leads. While the model writes,
the machine follows along. Before each choice, every token that has no arrow out of the
current state is **masked** (ruled out), and the choice is made among the tokens that are
left. The output cannot leave the format, because no step was allowed to.

What is real and what is a stand-in: the model is replaced by the *scores* table, one row
of scores per step, written into the input by hand. A real model would compute each row
from everything written so far; here a row depends only on the step number. The machine,
the mask, the choice among the allowed tokens and the parse check are the real mechanism.
Each token here is exactly one symbol of the format (a brace, a key, a whole string, a
whole number); each choice takes the highest-scoring token, without sampling.

Every input is decoded twice. First without the machine: the top score of each row is
marked *Unconstrained choice*, the tokens appear in writing order in the *unconstrained
output* sequence below the stage, and the machine then checks the finished text. Then with the
machine: in each row the masked tokens are marked *Not allowed here*, the best allowed
token is marked *Constrained choice*, and the machine's current state moves along the
arrows until it reaches the accepting state.

## Why it works

One invariant carries the whole argument: after every step, the text so far is the
beginning of at least one valid output, and the machine's state records which. A token is
chosen only if the state has an arrow for it, so the invariant survives each step. When
the accepting state is reached, the text is a complete valid output.

In **A string where a number belongs, and no closing brace: the mask blocks both** the
scores prefer "forty" after "age": and then prefer to stop. The unconstrained text
{"name":"Ada","age":"forty" fails the check at token 8. With the mask, the arrow out of
that state accepts only a number, so 42 is taken although its score is lower, and the stop
token is not offered until the brace is closed.

In **Scores that behave: the mask changes nothing** the top-scoring token is allowed at
every step, so both runs write the same text. The mask costs nothing when the model was
going to comply anyway. The note says the first text "happens to parse": without the
machine, nothing made that certain.

**A list with a trailing comma: the mask forces one more item** has a loop in its machine:
after a list item, a comma leads back to "expect an item". The scores choose a comma and
then a closing bracket. The mask refuses the bracket there, and the best allowed token is
another string.

## Cost

| Measure | Cost |
|---|---|
| Building the mask for one step, as shown | O(V · a): each of V tokens against the a arrows of the state |
| With the allowed tokens precomputed per state | O(V) to apply, O(states · V) memory |
| Choosing among the allowed tokens | O(V) |
| A whole output | steps × the above |

For real vocabularies of tens of thousands of tokens the per-state masks are precomputed
or cached, so that the mask adds little to the cost of computing the scores.

## Pitfalls

- **Valid is not correct.** The mask guarantees the form of the output and nothing about
  its content. In the trailing-comma input the constrained text lists "red" twice: the
  machine demanded an item and the stand-in scores supplied one. A real model forced away
  from its preferred token likewise writes something it scored lower.
- **The output limit still applies.** In **Seven steps for ten tokens: the limit cuts even
  a masked output short** every choice follows the format and the text is still
  incomplete when the steps run out. A parser must be ready for truncated output, or the
  limit must be generous.
- **Dead ends.** If some state has no allowed token in the vocabulary, decoding is stuck.
  A grammar has to be checked against the tokenizer it will run with.
- **Tokens do not line up with the format.** Real tokens are pieces of text: one may hold
  half a string or a quote and a comma together. Real implementations run the machine over
  characters and work out, for each state, which tokens can be read from it.
- **A finite machine cannot count.** Arbitrarily nested brackets need a stack. Formats
  with nesting are compiled to a pushdown machine, or nesting is limited to a fixed depth.
- **The stand-in is position-based.** After the mask changes a token, a real model would
  see the changed text and adjust its next scores. These rows cannot react.

## In practice

Model services and local inference libraries offer this as a JSON mode or as structured
outputs driven by a JSON Schema; the arguments of tool calls are produced the same way.
The schema is compiled to a grammar once and the mask is applied inside the sampling
loop. Callers still validate what they receive: the mask ensures the text parses, and it
is the program's job to check that the values make sense and that generation was not cut
off by the output limit.
