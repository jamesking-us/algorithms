## The idea

A system that handles many kinds of request does better with a specialist for each kind than with
one generalist prompt that tries to cover all of them. **Routing** puts a classifier in front: it
looks at each request, decides its kind, and passes it to the handler built for that kind. A
handler may be a prompt, a tool, a team of people, or a model. When the handlers are models of
different size and price, and the classifier's job is to send easy requests to a cheap one, the
same pattern is called **model routing**.

On screen the **routes** graph has the `router` on the left and the handlers on the right; the last
one is the default route. Each request adds a row to the **scores** table, with one score per
route. The highest score wins: its edge and cell are marked **Chosen route**, the handler shows
how many requests it has taken, and `cost` grows by that handler's price. A request the classifier
sends somewhere other than where it was meant to go is marked **Misrouted**.

What is real and what is not: the dispatch, the default route, the threshold and the cost
accounting are the mechanism as a real router has it. The classifier is a stand-in. It scores a
route by counting how many words of the request are on that route's keyword list, where a real
system would ask a small model or a trained classifier. Equal scores go to the earlier route, and a
best score under the threshold goes to the default. The costs are illustrative units, not prices of
anything.

## Why it works

Routing separates two decisions that are easier apart: what kind of request this is, and how to
handle that kind. Each handler can then be written, tested and improved for one kind only, and a
change to one cannot degrade the others.

- **Five requests that each fit one route clearly**: every request scores on exactly one route.
  All five reach the right handler for a cost of 13; sending everything to the dearest handler
  would have cost 30.
- **Requests with no keywords, or too few**: the threshold is 2 here. `do you have a student
  discount` scores nothing anywhere, and `is my card safe with you` scores 1 for billing, which is
  not enough evidence, so both go to `general`. The default route is what makes a router safe: an
  unfamiliar request gets a capable generalist and not a confident wrong specialist. It is also the
  most expensive handler in this input, so the threshold is a trade between cost and caution.
- **Model routing**: the routes are a large and a medium model, and the default is a small one.
  Requests with words like `design` or `refactor` go to the large model and `thanks` to the
  small one: 32 units where the large model for everything would cost 72.

Why a specialist beats a generalist is not shown here, since the handlers do nothing but count
what they receive. The topic shows the dispatch, and that its quality is the quality of the
classifier.

## Cost

Classification is one extra step per request, cheap next to the handling it steers: here it is m
word-list lookups for m routes, and in a real system one call to a small model. Total cost is the
sum of the chosen handlers' prices, which is where routing saves money when most requests are easy.
The saving is bounded by accuracy: a hard request sent to a cheap handler is answered badly, and
that cost appears in quality, not on the meter.

## Pitfalls

- **Taking keyword counting for classification.** In **Two requests whose words point the wrong
  way**, `my login works but the parcel never came` is about shipping, but `login` and `parcel`
  score one each and the tie goes to the earlier route, technical. `refund me the error is not a
  crash or bug` is a billing request with three technical words in it. A real classifier
  reads meaning and does much better than this, but it makes the same kind of mistake at a lower
  rate, and nothing in the pipeline notices: the wrong handler simply answers.
- **No default route.** A classifier forced to pick one of the specialists will pick one for every
  input, including the inputs none of them can handle.
- **Routes that overlap.** If two handlers could both take a request, the choice between them is
  arbitrary (here, list order). Routes should partition the requests, or overlaps should be
  resolved by an explicit rule.
- **Not measuring the router.** The count of right and wrong at the end of each run is only
  possible because the inputs say where each request was meant to go. A real router needs the
  same: a labelled sample, checked again whenever routes or prompts change.
- **Routing on the request alone.** A request that looks simple can need the strongest handler. A
  common remedy is escalation: start cheap, and pass the request up when a check on the answer
  fails.

## In practice

Customer-support systems route by topic to different prompts, tools and knowledge bases; coding
assistants route between a fast model for small edits and a stronger one for design; gateways in
front of several models route by expected difficulty to control spend. The classifier is usually a
small model asked for one label from a fixed list, sometimes a nearest-neighbour search over
labelled examples, and rarely keywords alone.
