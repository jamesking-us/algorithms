## The idea

Models come in sizes. A large one answers hard requests well and is slow and expensive. A
**small language model** is fast and cheap and is good enough for most easy requests. Under
**consumption-based pricing** every call is billed by the tokens it uses, so sending
everything to the large model means paying its price for the easy majority too. **Model
routing** is deciding, per request, which model should answer, and the number that shows
whether it paid off is **cost per task**: total spend divided by the requests handled.

A cascade is the simplest router. Every request goes to the cheap model first. It answers
and also reports a confidence. If the confidence is at or above a threshold the answer is
used. If not, the request escalates: the costly model answers and the cheap answer is thrown
away. The threshold is the one setting, and it buys accuracy with money.

The `requests` table has a column per request. Its rows are stand-ins for the two models:
`stand_in_models` draws whether the cheap model is right (more likely on easy requests), a
confidence, and whether the costly model is right, all from a seeded generator. Nothing calls
a model, and the prices (1 cent and 15 cents a call) and accuracies are illustrative. The
real mechanism is the routing and the sweep: for each threshold, the escalated requests are
marked, and the `sweep` table adds a row with the number escalated, the total cost and the
number of correct answers. The chart plots cost against the share correct.

## Why it works

A cascade pays off when the cheap model's confidence separates the requests it gets right
from those it gets wrong. Then a threshold can send only the second kind up. The straight
line on the chart joins "escalate nothing" to "escalate everything"; it is what escalating
requests at random would give. A useful cascade bends above that line.

Cost per task only means something at a given level of accuracy, so read the two columns
of the `sweep` table together.

- **trustworthy**: confidence tracks difficulty. Alone, the cheap model gets 7 of 16 right
  for 16 cents; the costly model alone gets 16 of 16 for 256 cents, since the cheap call is
  made first either way. Escalating below 60 sends 8 requests up and gets 15 right for 136
  cents: one answer fewer at about half the cost per task.
- **overconfident**: the same requests, but the cheap model reports 78 to 94 whatever the
  difficulty. Thresholds up to 70 escalate nothing. Below 90, nine requests escalate and
  only 11 are right, which is under the straight line: worse than choosing at random.
- **mostly-easy**: fourteen easy requests and two hard ones. Escalating below 40 sends just
  the two hard ones up: 15 of 16 right for 46 cents against 256.

## Cost

Routing one request is a comparison. A sweep over t thresholds and n requests is O(n · t),
and needs each request answered once by both models, with the right answers known, which is
an eval of its own. In operation the cascade costs the cheap price on every request plus the
costly price on the escalated share, and an escalated request also waits for two calls.

## Pitfalls

- **The stand-in's confidence is built to be informative or not.** Real models are often
  poorly calibrated: the number they state, or the probabilities of their tokens, may have
  little to do with being right. **overconfident** is the realistic failure, and a cascade
  must be checked on real traffic before it is trusted.
- **Escalation is not free of latency.** The user of an escalated request waits for both
  models. If most requests escalate, the cascade is slower and dearer than the costly model
  alone.
- **The threshold drifts.** It was tuned on one mix of requests. When the mix changes, so do
  the right threshold and the savings.
- **Accuracy is an average.** One answer in sixteen lost may be fine for search suggestions
  and unacceptable for a refund decision. Some request types should skip the cascade.
- **These numbers are illustrative.** Sixteen requests and invented prices show the shape of
  the trade and nothing about any real model.

## In practice

Cascades and routers are common wherever volume is high and most requests are simple:
classification, extraction, support triage, the exploratory steps of a coding agent. Some
routers are a separate small classifier that picks the model before any call is made, which
avoids paying for the discarded cheap answer. Others use a check in place of the confidence:
run the cheap model's code against the tests and escalate only on failure. Gateways that sit
in front of several providers usually offer such rules as configuration, with the realised
cost per task reported back.
