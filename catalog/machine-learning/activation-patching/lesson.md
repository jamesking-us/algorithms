## The idea

**Activation patching** is an experiment for finding which parts of a network are
responsible for a behaviour. Reading the weights rarely answers that. Patching asks a
causal question instead: if this one component had carried the value it carries on a
different input, how much would the output change?

It needs two inputs that differ in the one thing under study and give different outputs.

1. Run the network on the **clean** input and record every activation.
2. Run it on the **corrupted** input. The output changes.
3. For one component at a time, run the corrupted input again, but overwrite that
   component's activation with its recorded clean value and let everything downstream
   recompute. Measure how far the output moves back:

   restored = (patched output − corrupted output) / (clean output − corrupted output)

A component that restores 100% carries, on its own, everything that distinguishes the two
inputs. One that restores 0% either does not differ between the runs or does not matter to
the output.

On screen the **network** is drawn as a graph: an edge's label is its weight, a node's
badge is its activation. A hidden unit adds up weight × activation over its incoming edges
and applies ReLU; the output only adds. The node labelled 1 is a constant input, used for
thresholds. The clean run is shown edge by edge, then the corrupted run, then one patch
after another, with the patched unit marked. The **patching** table has one row per unit:
its clean and corrupted activation, the output with that unit patched, and the percentage
restored. A last row may patch two units together.

Everything shown is computed: the network is small and fixed, and its weights are in the
input. Nothing is trained, and the networks were wired by hand to make each case clear; a
real experiment patches a trained model, whose components are whole layers, attention
heads or positions rather than single units.

## Why it works

Overwriting an activation is an intervention, not an observation. Everything before the
patched unit is still the corrupted run and everything after is recomputed, so any change
in the output was caused by that unit's value alone. Sweeping the patch over all units
turns "which units correlate with the behaviour" into "which units the behaviour flows
through".

**One pathway carries it: x2 is switched off and h1 restores everything.** h1 fires only
when x1 and x2 are both on; h2 copies x3; h3 copies x1; m adds h1 and h2; the output is
m + 0.5 · h3. Clean has x1 = x2 = 1 and gives 1.5. Corrupting x2 to 0 gives 0.5. Patching
h1 restores 100%, and so does patching m, the next unit on the same path. h3 restores
0% although it is active and feeds the output: its value is the same in both runs. h2
restores 0% because it is 0 in both.

**The same network, another pair of inputs: now h2 matters and h1 does not.** Clean has
all three inputs on (output 2.5); the corrupted input switches x3 off (1.5). Now h2
restores 100% and h1 nothing. The result of patching is a statement about a network *and*
a pair of inputs, never about the network alone.

**Two redundant units: either one alone restores everything.** h1 and h2 both copy x, and
the output is on if either is. Patching h1 alone restores 100%; so does h2 alone; so do
both together. The single effects add up to 200% of a difference that is only 100%.
Effects are not additive, and a table of single patches does not say that there are two
copies of the signal.

**Two units that must fire together: each alone restores nothing.** The same wiring with
a threshold: g fires only if h1 and h2 are both on. Patching h1 alone restores 0%, h2
alone 0%, both together 100%. A sweep over single units would report that neither h1 nor
h2 matters, and only g. Finding them takes patching sets of units.

## Cost

| Measure | Cost |
|---|---|
| One run of a network with e edges | O(e) |
| Patching each of c components once | O(c · e) |
| Patching every pair | O(c² · e) |
| Memory | O(n) activations per recorded run |

Each patch is one forward pass. Sweeping every component of a large model over many
input pairs is expensive, and gradient-based approximations (attribution patching)
estimate all the single patches from two forward passes and one backward pass.

## Pitfalls

- **The answer depends on the pair of inputs.** The first two inputs use one network and
  reach opposite conclusions about h1 and h2. A unit that restores 0% is unimportant for
  this contrast, not in general.
- **Redundancy hides and inflates.** With backups, single patches can each look
  sufficient, as in the third input. Knocking one copy out instead (ablation) would show
  no effect at all, because the other copy takes over.
- **Joint effects are invisible one unit at a time.** The fourth input.
- **Direction matters.** Copying clean activations into the corrupted run shows what is
  *sufficient* to restore the behaviour. Copying corrupted activations into the clean run
  shows what is *necessary*. On the redundant pair the two disagree.
- **The corrupted input must be a fair contrast.** If it differs from the clean one in
  several ways, the patch restores a mixture of them. Replacing an activation with zeros
  or noise instead of a real run's value can push the network into a state it never
  visits.
- **Hand-wired networks.** These four cases are constructed. In a trained network the
  same patterns occur mixed together and spread over many components
  (`machine-learning/superposition`).

## In practice

Activation patching is a basic tool of mechanistic interpretability, also known as causal
tracing or interchange intervention; the idea comes from causal mediation analysis. It has
been used to locate where a language model stores a fact about a subject (patching hidden
states position by position and layer by layer), and to map circuits of attention heads
for tasks such as picking the indirect object of a sentence. Refinements patch individual
paths between components instead of whole activations, and automated circuit discovery
repeats the experiment over every edge of the computation graph.
