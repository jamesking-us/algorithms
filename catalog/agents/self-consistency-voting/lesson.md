## The idea

A model's output is sampled, so the same question asked twice can get two different answers
(**non-determinism**). **Parallelization** turns that from a nuisance into a tool by making several
calls at once, in one of two ways.

**Voting.** Ask the same question n times and keep the most common answer. Sending one request out
to many workers at once is a **fan-out**; the tally at the end is the join. Related patterns differ
only in how the winner is picked: **best-of-N** keeps the candidate a grader scores highest, and in
a **multi-agent debate** the candidates argue before a judge or a vote decides.

**Sectioning.** Split one job into independent parts, give each part to its own worker, and join
the results.

On screen, the voting inputs show one vote in full and then measure many. The **answers** list
fills as the answers arrive, and the **tally** counts them, with the **Right answer** marked. The
winner turns **Winner, right** or **Winner, wrong**. Then the **accuracy** chart is drawn: for each
size of vote, 1000 separate votes are held, and the chart shows what percentage of them picked the
right answer, one line for each value of p, the chance that a single answer is right.

What is real and what is not: the tally, the plurality rule and the measurement are real. The
model is a stand-in called `noisy_answer`: it returns the right answer with probability p and
otherwise one of the wrong ones, each call independent of the others. Every percentage on the
chart is a property of that stand-in and of the seed, not a measurement of any model.

## Why it works

Voting does not make any single answer better. It works when errors disagree with each other more
than right answers do. If each call is right with probability p and wrong answers are spread out,
right answers pile up on one option while wrong ones scatter, and with enough votes the pile is
the tallest. The precise condition is that the right answer is more likely than each single wrong
answer. When that holds, more votes raise accuracy towards 100%. When it fails, more votes lower
it towards 0%, because the vote converges on whichever answer is most likely.

- **Two possible answers**: with only one wrong answer the condition is p above one half. At
  p = 65% the line climbs from about 68% for a single answer to about 95% for 25. At p = 45% it
  falls from about 47% to about 30%: the same procedure, applied to a model that is usually wrong,
  makes it reliably wrong.
- **Five possible answers, errors spread evenly**: at p = 40% a single answer is wrong more often
  than right, and voting still helps, because each wrong answer gets only 15%. The one vote shown
  is won with 4 answers of 11. At p = 15% each wrong answer is likelier than the right one, and
  the line falls.
- **Most errors land on the same wrong answer**: four options, but 8 errors in 10 choose answer 0.
  At p = 35% that mistake has 52% of the answers, and the vote settles on it more firmly as it
  grows. At p = 60% the same shared mistake has 32% and the vote is fine.

**Sectioning** needs no probability. Twelve documents with reading times in the **job** array are
cut into three runs of neighbours; each worker totals its run into **results**, and the join adds
them. The answer is the same as one worker would get; the time is that of the largest part, 160
units against 450.

## Cost

A vote of n answers costs n calls, so n times the tokens, for one answer. Because the calls run
side by side, the latency is about that of one call (the slowest of the n). The return diminishes:
each doubling of n buys less accuracy than the one before, and it buys nothing at all in the cases
above where the line falls. Sectioning costs the same total work as doing the job in one piece,
plus the instructions repeated for each worker; what it saves is elapsed time, down to the largest
part, which is why even parts matter.

## Pitfalls

- **Assuming independence.** The stand-in's calls are independent by construction. Calls to one
  real model with one prompt are not: they share the model's blind spots, so they tend to make the
  same mistake, which is the **shared mistake** case. Agreement among samples of one model is weak
  evidence of being right. Varying the prompt or the model makes the errors less alike.
- **Reading the chart as fact about models.** The curves follow from the chosen p and the weights
  of the wrong answers. They show how voting behaves given those numbers, not what the numbers
  are for any real system; that has to be measured on real tasks.
- **Voting on free text.** Answers must be comparable to be counted. Short answers (a number, a
  label, yes or no) can be tallied directly; longer ones need a step that extracts or normalises
  the part to vote on.
- **Ties.** With an even number of votes or many options, ties are common. This implementation
  gives a tie to the answer that arrived first; choose a rule and state it.
- **Sectioning dependent work.** Parts that need each other's results cannot run side by side. Cut
  where the work is independent, and check the joined result as a whole.

## In practice

Sampling an answer several times and taking the majority is a standard way to steady answers to
questions with short answers, such as arithmetic, classification and multiple choice. Review tools
run several reviewers with different instructions over the same change and keep what more than one
reports. Sectioning is used wherever a job is a batch: summarising many documents, checking many
files, translating many strings. All the times and probabilities in these inputs are illustrative.
