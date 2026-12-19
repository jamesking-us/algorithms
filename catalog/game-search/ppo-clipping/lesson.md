## The idea

Policy gradient learns from experience: try actions, then make the ones that did better
than average more likely. Experience is expensive, so one would like to take several
gradient steps on each batch instead of one. But after the first step the policy has
changed, and the batch was collected by the old one. The usual correction weighs each
sample by the **probability ratio**

  ratio = π_new(action) / π_old(action)

and maximizes the **surrogate objective**: the average of ratio × advantage, where the
advantage says how much better than average the sample's reward was. At the first step the
ratio is 1 and this is ordinary policy gradient.

Nothing in the surrogate stops it from being pushed too far. Its gradient for a sample is
proportional to the ratio itself, so the more a lucky action has already gained, the harder
the next step pushes it. Several epochs on one batch can move the policy a long way on the
strength of a few samples.

**PPO's clipped objective** takes, for each sample, the smaller of ratio × advantage and
clip(ratio, 1 − ε, 1 + ε) × advantage. In effect: once a sample's ratio has left the band
[1 − ε, 1 + ε] in the direction its advantage wants (above 1 + ε for a good action, below
1 − ε for a bad one), that sample stops contributing to the gradient. Moving in the other
direction is never blocked.

What is real and what is a stand-in: the environment is a three-armed bandit with
scripted rewards: arm A pays 1, B 2, C 3 on average, plus Gaussian noise from a seeded
generator. The policy is a softmax over three preferences. The batches, advantages, ratios,
clipping and gradient steps are the real computation.

On screen the table *batch* shows, for the run being drawn, each arm's mean, how often the
last batch pulled it, its average advantage, its probability before and after the epochs on
that batch, and the ratio, marked when it is outside the clip band. The chart *ratio*
(logarithmic) draws each arm's ratio per iteration with the band's edges; *return* draws
every run's expected reward against the best arm's.

## Why it works

In **Without clipping, a lucky batch locks the policy onto a bad arm** both runs start
uniform. The unclipped run's first batch favours C, and twenty epochs push C to 96% at
once; it looks good. At iteration 7 the batch contains a single pull of A (a 2% chance)
that happened to beat the batch average. Twenty epochs on that one sample drive A's ratio
to 45: A goes from 2% to 96%, and with A nearly always pulled there are no other samples
left to undo it. The run ends at an expected reward of 1.07. The clipped run on the same
seed moves in small steps and ends on C, 2.97.

**Clip 0.2 settles on the best arm where the unclipped run locks onto a worse one** shows
the same on another seed: clip 0.2 ends pulling C 99% of the time, the unclipped run B
100%. The ratio chart also shows what clipping does not do: ratios do leave the band, to
1.7 or 0.3. Clipping removes a sample's push once its own ratio is out of the band, but
other samples' pushes still move every probability through the softmax. It limits the
incentive, not the ratio.

**Epsilon 0.02: every update is cut short, so learning is slow** has a band so narrow that
most samples stop pushing almost at once. The run is safe but slow: after twelve
iterations it pulls C only 88% of the time. **Epsilon 5: the band is so wide that clipping
almost never acts** is the other extreme: the clipped run behaves like the unclipped one
and locks onto B.

A single seed can mislead, so every input ends by training each run again with seeds 1 to
40. Unclipped training locks onto a worse arm (at least 90% on it) in 10 of 40 runs, clip
0.2 in 2, clip 0.02 in 1, clip 5 in 8; the average expected reward is highest for clip 0.2
(2.79). Clipping is not a guarantee, it shifts the odds.

## Cost

| Per iteration | Plain policy gradient | PPO |
|---|---|---|
| Samples collected | B | B |
| Gradient steps on them | 1 | E epochs |
| Work per step | O(B · actions) | the same, plus a ratio and a comparison per sample |
| Extra memory | none | the old policy's probabilities for the batch |

The point of PPO is the middle row: E steps per batch for the price of one batch. Clipping
itself costs almost nothing.

## Pitfalls

- **The ratio is not bounded.** As the second input shows, ratios can leave the band;
  implementations often also stop the epochs early when the policy has moved too far, as
  measured by the average change in log-probability.
- **ε is a real choice.** Too small and learning crawls; too large and it is no protection.
  Values around 0.1 to 0.3 are common.
- **Clip in the right direction only.** A sample whose ratio moved the wrong way (a good
  action that became less likely) must keep pushing back. Taking the minimum of the two
  terms does exactly this.
- **Advantages need a baseline.** Here the baseline is the batch's average reward. Without
  one, every reward is positive and every pulled arm is pushed up.
- **A bandit is the simplest case.** In a real task the policy is a network over states,
  advantages are estimated with a learned value function, and states repeat across
  episodes.

## In practice

PPO is one of the most widely used reinforcement-learning algorithms: it is simple, it
reuses each batch several times, and it is forgiving of its settings. It has been used to
train game-playing and robot-control agents, and to fine-tune language models against a
reward model fitted to human preferences (see Preference learning: reward models and DPO).
In those settings the policy also gets a penalty for moving away from a reference model,
which plays a role similar to the clip band at a larger scale. Policy gradient (REINFORCE)
and actor-critic show the plain gradient that PPO makes safer to reuse; multi-armed bandits
and Thompson sampling treat the same bandit as an exploration problem.
