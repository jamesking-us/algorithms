## The idea

A language model reads its whole conversation again on every request, and it can only be sent
so much: the **context window** is the most tokens one request may hold. An agent's
conversation keeps growing, mostly with tool results, so sooner or later it does not fit.
**Compaction** replaces the older part of the conversation with a short summary that keeps the
decisions and drops the detail. **Context editing** is a narrower cut: old tool results are
cleared and everything people and the model said stays. Either one is triggered by a **token
budget**, a threshold set below the window, because waiting for the window itself to fill
means losing turns with no say in which. There is a second reason to stay well below the
window, **context rot**: models tend to use a long, cluttered context less reliably than a
short one. That effect is not simulated here.

The `context` array has one bar per turn, as tall as the tokens that turn still costs. Tool
results are blue and turns that record a decision are green. A turn that was cleared or
dropped goes grey, and a summary block is purple. The `context size` chart draws the total after
every turn against the `window` line and, when a strategy is on, the `threshold` line.
`decisions kept` counts how many of the decisions made so far are still somewhere in the
context.

What is real here is the bookkeeping: the token count, the threshold test, which turns each
strategy removes and what is left. No language model runs. The conversation is a script, each
turn's token count is a number in that script, and the summary is a stand-in: the script flags
the turns that record a decision, and `scripted_summary` keeps one line of 6 tokens for each
of them. All numbers are illustrative.

## Why it works

The total only grows by one turn at a time, so testing it after each turn catches the first
turn that crosses the threshold. Each strategy then removes a known amount, and the newest
`keep_recent` turns (4 here) are never touched, so the model always sees the last exchange
word for word.

All three inputs play the same 22 turns, 420 tokens in all, through a window of 240.

- **no-compaction**: nothing happens until turn 11 brings the total to 242. The oldest turn
  is dropped to make room, and that turn is the task itself, "fix the failing login test".
  Six more overflows follow. By the end 3 of the 6 decisions are gone, including the
  instruction not to change the public API, and the chart rides along the window line.
- **summarise**: the threshold is 170. At turn 8 the total reaches 180 and everything up to
  turn 4 is folded into one 6-token line: the context drops to 71. Two more compactions
  follow, and each new summary absorbs the previous one, growing to 24 and then 30 tokens.
  The chart is a sawtooth that never comes near the window, and all 6 decisions survive.
- **clear-tool-results**: each pass cuts the old tool results down to a 2-token placeholder
  and leaves the rest. All 6 decisions survive here too, and nothing was rewritten. But the
  conversation text is never removed, so the level the context falls back to drifts upward
  (99 after the first pass, 175 after the last), the total touches 234, and a longer
  conversation would overflow.

## Cost

Adding a turn and testing the threshold is O(1). One compaction looks at every turn it folds,
O(n) for n turns, but a turn is folded into a summary once and cleared once, so the
bookkeeping is O(1) per turn amortised. The cost that matters in a real system is not this
arithmetic: a summary is written by the model, which means one extra request that reads the
whole context being compacted. Space is the window itself.

## Pitfalls

- **The summary here is perfect, and real ones are not.** The stand-in keeps every flagged
  decision because the script says which turns matter. A model writing a summary has to judge
  that itself and can drop a constraint or state it slightly wrong, and every later summary
  is made from the earlier one, so a loss is permanent.
- **Compact before the window, not at it.** The threshold must leave room for the next turn
  and the reply. In **no-compaction** the choice of what to lose is made by position alone.
- **Keep the recent turns verbatim.** Folding the turn the model is in the middle of
  answering leaves it without the question.
- **Clearing a tool result can lose information.** A cleared result is gone unless the
  conversation recorded what was learned from it. Here decisions are never in tool turns,
  which is a property of the script.
- **Context editing alone does not bound the context.** It only removes one kind of content,
  as **clear-tool-results** shows.
- **Tokens here are scripted counts.** Real counts come from the model's tokenizer and are
  not a round number per turn.

## In practice

Coding agents and chat applications with long sessions do some form of this: an automatic
compaction when the context passes a set share of the window, a command to trigger one by
hand, and often tool-result clearing as a cheaper first step, with summarising as the
fallback. Many systems also write important state to files outside the context (notes, a
plan, a task list) so that it survives any compaction, and some start a fresh context for
each subtask instead of letting one grow. Dropping the oldest turns with no summary is still
what the simplest chat clients do.
