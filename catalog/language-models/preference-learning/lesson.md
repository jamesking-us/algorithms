## The idea

It is hard to write down a score for how good an answer is, but easy to say which of two
answers is better. Preference learning turns such comparisons into training signal, in one
of two ways.

**A reward model.** Give every answer a score r. The **Bradley-Terry** model says answer w
beats answer l with probability sigmoid(r_w − r_l): equal scores mean a coin flip, a gap of
2 means 88%. Fitting the scores means maximizing the log-probability of the comparisons that
were actually made, by gradient ascent. Each comparison pushes the winner's score up and the
loser's down, by how surprised the model still is: 1 − sigmoid(r_w − r_l). A policy is then
trained to earn high reward while staying close to a **reference** policy.

**Direct preference optimization (DPO)** skips the reward model. It trains the policy
itself on the same pairs. For a pair (w, l) its margin is β times how much more the policy
favours w over l than the reference does, in log-probabilities, and it maximizes
log sigmoid(margin): the same Bradley-Terry likelihood, with β · log(policy / reference) in
the place of the reward.

The two meet at one formula. The best policy for "high reward, but close to the reference"
reweights the reference by exp(reward / β). So after both are trained, the policy DPO found
should match the reference reweighted by the learned rewards, and each input's last note
checks that it does.

What is real and what is a stand-in: there are five canned answers, A to E, and a scripted
labeller. Each answer has a hidden quality and a length; the labeller prefers the answer
with the higher quality (plus, when biased, a bonus per word of length) after Gaussian noise.
The "policy" is a softmax over the five answers, not a model that writes text. The
Bradley-Terry fit, the DPO updates and the closed-form comparison are the real computations.

On screen the table *wins* counts how often each answer (row) beat each other (column).
The chart *reward model* follows the five scores during fitting. The table *answers* has
the hidden quality and length, the learned reward (marked *Ranked as truly* when the answer
sits in its true place in the ranking, *Ranked out of place* when not), the reference policy and one policy column per β,
filled in after DPO epochs 1, 2, 4, 8 and so on.

## Why it works

In **A noise-free labeller: the reward model ranks the answers as their quality does**
every comparison goes to the better answer. The rewards spread out in the right order, A
to E. DPO with β = 1 moves A from the reference's 20% to 97%, and exp(reward / β) applied to
the reference predicts the same 97%: the two routes find the same policy.

**A noisy labeller: fewer clear wins, so rewards and the policy spread out** adds noise to
every judgement. Close pairs are sometimes decided the wrong way, the rewards end closer
together, and the policy is less sure: A gets 80%, again matching the prediction. Noise in
the labels becomes caution in the policy, which is what it should be.

**Two values of beta: a small beta lets the policy move far from the reference, a large one
keeps it close** trains two policies on the same pairs. With β = 0.1 the policy puts
essentially all its weight on A; with β = 2 it gives A 52% and leaves much of the
reference's spread in place. β is the price of moving away from the reference.

**A labeller who likes long answers: the reward model learns the bias too** gives the
labeller half a point per word. B (padded) and D (long and vague) now win comparisons
they should lose; the rewards rank B > D > A > C > E, and the policy favours B. Nothing in
either method can tell a real preference from a bias of the labeller: both learn exactly
what the comparisons say.

## Cost

| Step | Work |
|---|---|
| Labelling | one human (here scripted) judgement per pair: the expensive part |
| Fitting rewards | O(pairs) per epoch for E epochs |
| DPO | O(pairs) per epoch, needs log-probabilities from the policy and the reference |
| Reward model then policy | two trainings, the second sampling fresh answers |

DPO needs no separate reward model and no sampling during training, which makes it simpler
and cheaper. The reward-model route can score answers the labellers never saw, which DPO
cannot.

## Pitfalls

- **The labels define the target.** A labeller's bias, here a liking for length, is
  learned as faithfully as a real preference. Reward hacking (see that topic) is the same
  failure at training time.
- **Few comparisons, uncertain rewards.** Forty comparisons among five answers leave some
  pairs barely compared; the fitted gaps are noisy.
- **β too small** lets the policy collapse onto one answer and forget everything the
  reference knew; **β too large** barely changes it.
- **Only differences of reward are learned.** Adding a constant to every reward changes
  nothing; reading a reward of 0 as "neutral" is a mistake.
- **This is a toy.** Five fixed answers stand in for everything a model could write, and
  the "policy" is five numbers. A real policy is a language model and its log-probabilities
  are sums over the tokens of an answer.

## In practice

Preference data is how chat models are tuned after pretraining: people (or other models)
compare pairs of responses, and either a reward model is fitted and a policy optimized
against it, or the policy is trained directly with DPO or one of its variants. Reward models
are also used on their own to rerank several sampled answers. In both setups much of the
effort goes into the data: clear guidelines, several judges per pair, and checks for
known biases such as length, which is why the last input here is a classic. Policy
gradient and PPO clipping show the reinforcement-learning side of the reward-model route.
