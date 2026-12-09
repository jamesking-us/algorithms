## The idea

William Kermack and Anderson McKendrick (1927) split a population into three groups:
**susceptible** (S) people who can catch the disease, **infected** (I) people who have it
and pass it on, and **recovered** (R) people who are immune. This topic runs the idea two
ways side by side.

The grid is 100 people. Each day, every infected person (vermillion, "Infected") meets
four people, either the neighbours above, right, below and left, or four people picked
at random from the whole grid. Each one met who is susceptible catches the disease with
probability `β`. Then the infected person recovers (green, "Recovered") with probability
`γ`. A day is worked out from the day before, so somebody infected today starts passing
it on tomorrow. People vaccinated before the start are blue ("Vaccinated") and count as
recovered.

The **basic reproduction number** `R0` is how many people one case infects in a
population where everyone is susceptible: four contacts a day, each infected with
probability `β`, for `1/γ` days on average, so `R0 = 4β/γ`. The input gives `R0` and `γ`,
and `β` follows. The equations describe a well-mixed population with the same `R0`, as
fractions of the whole:

`S' = −b·S·I`,  `I' = b·S·I − γ·I`,  `R' = γ·I`,  with `b = R0·γ`

and are integrated with RK4 (four steps a day). The chart shows the grid's S, I and R as
"S grid", "I grid", "R grid", and the equations' as "S model", "I model", "R model".

**R0 = 3, random contacts: close to the equations** follows the model closely: the
infected peak at 28% of the grid (31% in the model) and after 30 days only 7% have never
been ill (6.3% in the model). **R0 = 3, neighbours only: a slow, smaller epidemic** uses
the same `R0`, but the disease spreads as fronts across the grid; infected people meet
the same, mostly already infected or recovered neighbours, the peak is only 14%, and half the
grid is still susceptible on day 30. In **R0 = 0.8: the outbreak fizzles** the three
first cases recover without passing it on, and the grid stops on day 20. **R0 = 3 with
70% vaccinated: herd immunity** has only 30% susceptible: each case now infects about
`3 × 0.3 = 0.9` people on average, and the outbreak dies out after 10 days with three more
people infected.

## Why it works

At the start almost everyone is susceptible, and each case causes `R0` new ones: if
`R0 > 1` the number of cases grows exponentially, if `R0 < 1` it shrinks. As people
recover, fewer contacts are susceptible; once the susceptible fraction falls below
`1/R0` each case causes fewer than one new one and the epidemic turns. That threshold is
also why vaccination works without vaccinating everyone: protecting more than
`1 − 1/R0` of the people (two thirds for `R0 = 3`) keeps any outbreak small. The
equations even give the final size: the fraction `s∞` never infected solves
`s∞ = exp(−R0 · (1 − s∞))`, about 6% for `R0 = 3`.

The equations assume everyone is equally likely to meet everyone. Random contacts on the
grid make that true, so the two agree up to chance. Neighbour-only contacts break it:
infections cluster, and a person's contacts are likely to be infected or recovered
already, which lowers the real reproduction number well below the nominal `R0`.

## Cost

A day on the grid looks at every person and, for the infected, four contacts: `O(n)` for
`n` people, plus one random number per susceptible contact and per infected person. The
equations cost `O(1)` per step whatever the population: that is their appeal, and they
are exact for very large, well-mixed populations. The grid can model what they cannot:
geography, households, varying contacts, at the price of many runs to average out chance.

## Pitfalls

- **Updating in place.** Someone infected earlier the same day must not infect others
  that day, or the epidemic races through the grid in reading order. New infections go
  into a copy of the grid.
- **Calling β "R0".** `R0` depends on contacts per day, infection probability and how long
  people stay infectious together; doubling contacts doubles it.
- **Small numbers.** With three cases, chance dominates: an `R0 = 3` outbreak can die out
  early, and an `R0 = 0.8` one can cause a few cases. The equations never die out; their
  infected fraction only gets very small.
- **Equations without step control.** With large steps the integrator can make `S`
  negative; RK4 with a quarter of a day is plenty here.

## In practice

SIR and its extensions (SEIR with an exposed stage, age groups, waning immunity) are the
workhorse models of epidemiology, used to estimate `R0` from case counts, plan
vaccination and judge interventions. Agent-based simulations on contact networks are used
where mixing is far from uniform, for example for schools, hospitals and travel. The same
equations describe the spread of rumours, computer worms and new products.
