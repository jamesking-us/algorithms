## The idea

[Q-learning](../../game-search/q-learning/) and
[policy gradient](../../game-search/policy-gradient/) learn from reward, by trial and error.
**Imitation learning** skips the reward: an expert already knows what to do, and the learner
copies it.

The plainest form is **behaviour cloning**. Record the expert at work, as pairs of "state,
move the expert made", and train a policy on the pairs as an ordinary supervised problem.
The trouble is where the data comes from. The expert is good, so it only visits the states a
good agent visits. The first time the learner makes a mistake, it is somewhere the expert
never was, with nothing to copy.

**DAgger** (dataset aggregation) repairs that with a loop:

1. Clone the expert from its demonstrations.
2. Let the **learner** act, and record the states *it* reaches.
3. Ask the expert what it would have done in each of those states, and add the answers to
   the data.
4. Retrain on everything and go back to step 2.

The world is a corridor along the top row with four pits below it. The floor slopes: when
the learner acts, 15 times in 100 it slides one cell down instead of making its move. The
grid `expert` shows the expert's move in every cell. The grid `learner` shows the learner's
policy, with the cells the expert has labelled highlighted. After every round the learner
walks 100 test episodes; `success %` and the plot are the share that reach the goal. The
first test walk after cloning and the first after the last round are shown move by move.

What is real and what is a stand-in: the expert is computed, a breadth-first search from the
goal that always answers with a shortest-path move. The learner is a stand-in for a trained
model. It is a table of the labelled cells, and in a cell with no label it plays the move
that is the answer most often elsewhere. A neural policy would generalise in a less crude
way, but it fails for the same reason.

## Why it works

The expert's demonstrations never slip, so they label the eight corridor cells, all with
"right". The learner's default is therefore "right" everywhere. In a pit, "right" is a wall,
so a cloned learner that slides into a pit pushes against that wall until the episode ends.
Play **cloning**: 43% of the test walks arrive after cloning, and eight more rounds of
demonstrations leave it at 46%. The demonstrations repeat the same eight cells and the table
does not change; the curve only wobbles with the luck of the slips. A walk survives when it
does not slip above any of the four pits, which happens with probability 0.85⁴, about 52%.

**dagger** starts from the same 43%. Then the learner's own walks fall into pits, the expert
is asked about those cells and answers "up", and the table gains an entry. Each pit is
repaired once the learner has been seen in it. The curve reads 54, 69, 72, 69, 84 and then
100% from round 6 on, with 12 labelled cells: the eight of the corridor and the four pits.
The training data now covers the states the learner's own policy visits, which is exactly
the distribution it will be tested on.

**no-slips** removes the slope. The learner never leaves the corridor, the demonstrations
cover everything it sees, and cloning scores 100% at once. Cloning is not wrong. It is
fragile wherever the learner can drift.

## Cost

Cloning costs `d` demonstrations of length `L`, and one training run. DAgger adds, in each
of `r` rounds, `k` walks of the learner, one expert query per state visited, and a
retraining on the whole growing dataset: `O(r · k · L)` queries. The counter `expert
queries` is the real bill: 295 for **dagger** against 144 for **cloning**. When the expert
is a person labelling by hand, or an expensive planner, that number decides whether the
method is affordable.

## Pitfalls

- **Errors compound.** A cloned policy that errs with probability ε per step does not lose
  ε per step. One error moves it off the data, where it keeps erring. Over an episode of
  `T` steps the loss can grow like `ε T²`; DAgger brings it back to order `ε T`.
- **More of the same data does not help.** **cloning** shows it: the missing states are
  missing from every demonstration.
- **DAgger needs an expert that can be queried anywhere.** That means answering "what would
  you do here?" for states the expert would never have got into, including dangerous ones.
  A recording of past behaviour cannot do it.
- **The learner drives during data collection.** It will visit bad states by design. On a
  physical system that needs a safety net.
- **Luck in the rollouts.** A pit is repaired only after a walk has fallen into it. Over
  seeds 1 to 30, DAgger ends at 100% on 21 of them and never below 78%; cloning ends between
  43% and 61%.
- **The learner never beats the expert.** It copies answers. There is no reward to tell it
  the expert was wrong.
- **What this page leaves out.** The table learner has no model to train, so "retrain" is
  one pass that recomputes the default move. With a real model each round is a full
  supervised training run.

## In practice

Behaviour cloning goes back to a 1989 system that steered a van from camera images, and its
authors already had to synthesise off-centre views to teach recovery. DAgger was published
in 2011 with the guarantee quoted above. Driving and robot manipulation still lean on
imitation, with DAgger-style corrections collected by letting a person take over when the
learner goes wrong. Training a language model to predict the next word of human text is
behaviour cloning too, and it has the matching weakness: the model is trained on text that
people wrote and is then run on text that it wrote itself.
