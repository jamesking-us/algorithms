## The idea

Two players repeat the same game many times. Neither knows the best way to play; each only sees
what happened. **Regret matching** is a rule for learning from that alone, and a remarkably
simple one.

After every round a player asks, for each action it could have played: how much more would I
have won had I played that, against what the other player actually did? That difference is the
action's **regret** for the round, positive if the action would have done better, negative if
worse, zero for the action played. The regrets are added up round after round. The next round's
**strategy** plays each action with probability proportional to its positive total regret, and
uniformly when no regret is positive.

In rock-paper-scissors, if you played rock and the other player played paper, you lost 1. Paper
would have drawn (regret 1) and scissors would have won (regret 2). Your next strategy leans
towards scissors.

On screen the **player regrets** bars show each player's total regret for each action; only the
positive ones count. The **strategies** table shows each player's strategy of the moment ("now")
and the average of all the strategies it has played so far. The first three rounds are shown one
by one, with the actions played marked; after that the table and bars are updated every 200
rounds (every 100 in the last input). The **player 1 strategy** chart plots the average probability of each action and the
current probability of rock, against dashed lines at the equilibrium.

**What is real and what is a stand-in.** The rule is exactly the published algorithm. The games
are tiny, and the "opponent" in the last input is a fixed random mix, a stand-in for a player who
does not adapt.

## Why it works

A rule has **no regret** if, over many rounds, its average payoff does as well as the best single
action would have done in hindsight against the same sequence of play. Regret matching has this
property: the average regret of every action falls towards zero, at a rate of about 1/√T after T
rounds, whatever the other player does.

In a two-player zero-sum game, if both players have no regret, their **average** strategies
converge to a **Nash equilibrium**: a pair of strategies where neither can gain by changing
alone. The strategies of the moment need not converge at all.

**Rock-paper-scissors: the average strategy settles at a third each.** Both players learn. The
chart's line for "rock now" jumps between 0 and 1: as soon as one player leans towards rock, the
other's regret for paper grows, and it leans towards paper, which makes scissors attractive to
the first, and so on round the cycle. Yet the averages flatten towards the dashed line at one
third. After 1000 rounds player 1's average is rock 35%, paper 34%, scissors 31%.

**Rock beats scissors by 2: the equilibrium moves to half paper.** Rock now wins 2 against
scissors, and scissors loses 2. Rock looks stronger, but that makes paper, which beats rock, more
valuable, and the equilibrium is rock 25%, paper 50%, scissors 25%. The players are not told
this; the regrets find it. After 1000 rounds the average is 26%, 49%, 24%.

**An opponent that plays rock half the time: regret matching learns paper.** Player 2 plays rock
50%, paper 30% and scissors 20%, whatever happens. Paper wins on average 0.5 − 0.2 = 0.3 per round
against this mix, more than either other action, so its regret keeps growing while the others'
keep falling. Within twenty rounds player 1's chance of rock has fallen to zero, and over 500
rounds it plays paper 97% of the time on average. Against a player who does not adapt, no regret means
finding the best reply.

## Cost

| Measure | Cost |
|---|---|
| One round, n actions | O(n) to update the regrets, the strategy and the average |
| Memory | O(n) per player: the regrets and the strategy sums |
| Rounds to reach an average within ε of equilibrium | about 1/ε² |

The rule needs no model of the game beyond the payoff of each action against what was played,
which is why it scales: the same update, applied at every decision point of a large game, is the
core of the methods that solve poker.

## Pitfalls

- **Only the average converges.** The strategy of the moment cycles forever in
  rock-paper-scissors. Playing the last strategy is not playing the equilibrium; the averages
  are the answer.
- **Convergence is slow.** The error falls like 1/√T. After 1000 rounds the averages are still a
  few points off. Variants that discount early regrets or floor negative regrets at zero
  (regret matching+) converge much faster in practice.
- **The guarantee is for two-player zero-sum games.** In general-sum or many-player games the
  averages converge to a weaker notion, a coarse correlated equilibrium, which need not be a
  Nash equilibrium.
- **Randomness matters.** The actions are drawn at random from each strategy, so the regrets and
  averages here depend on the seed; a version that adds the expected regrets instead of sampled
  ones moves more smoothly.
- **Toy games.** Three actions and a fixed table. Real applications have enormous games in which
  each decision is reached only through a sequence of earlier ones.

## In practice

Hart and Mas-Colell (2000) introduced regret matching and proved that it leads play to
correlated equilibrium. Zinkevich, Johanson, Bowling and Piccione (2007) extended it to games
with sequences of moves and hidden information as **counterfactual regret minimisation** (CFR):
regret matching runs at every information set, with regrets weighted by the chance of reaching
it. CFR and its variants, with regret matching+ from Tammelin (2014), were used to solve
heads-up limit hold'em poker and are part of the programs that beat professional players at
no-limit poker. The topic on minimax shows the exact solution of games with perfect information;
the topics on the multi-armed bandit and Thompson sampling show learning from payoffs when the
other side is nature, not an opponent.
