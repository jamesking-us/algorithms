## The idea

A service writes millions of log lines, but most of them come from a few hundred print
statements: `connected to node-7 in 12 ms` and `connected to node-3 in 8 ms` are one
**template**, `connected to <*> in <*> ms`, with two variable parts. **Log template mining**
recovers those templates from the lines alone, without access to the source code, so that
logs can be counted, searched and alerted on by event type.

This topic follows **Drain**, an online parser that handles one line at a time:

1. Split the line into tokens at spaces.
2. Route it down a **parse tree of fixed depth**: first to the node for its number of tokens
   (`len 6`), then to a node for its first token. A first token that contains a digit is
   probably a variable, so it is routed as `<*>`.
3. The leaf holds the few templates seen so far with that length and first token. Compare the
   line with each: the **similarity** is the share of positions where the two have the same
   token, with `<*>` positions counting as neither.
4. If the best similarity reaches the **threshold**, the line joins that template, and every
   position where they differ becomes `<*>`. Otherwise the line becomes a new template.

The `parse tree` graph grows as lines arrive; the route of the current line is marked
**Route** and each template leaf shows its count. The variables show the line being parsed,
the template it is compared with (and then the one it joins), and the similarity as matching
tokens over the line's length. The `compare` table puts the line and the template side by
side, one token per column, and marks each template token **Agrees**, **Differs** or
**Wildcard**. When every line is parsed, the `templates` list shows each template with the
number of lines it covers.

This is the real algorithm, with the tree's depth set to one token after the length and
without Drain's limit on children per node. The log lines are invented, and the threshold is
an integer percentage.

## Why it works

Lines from one print statement have the same number of tokens and almost always the same
constant first word, so the tree sends them to the same leaf, and each line is compared with
a handful of templates rather than all of them. Within a leaf, constant tokens agree and
variables differ, so a high share of agreeing positions means "same statement".

- **threshold-60**: four templates for nine lines. The second `connected` line agrees in 4 of
  6 positions (66%), so the node name and the time become `<*>`. `user carol logged out`
  agrees with `user <*> logged in` in 2 of 4 positions, 50%, below the threshold, so it starts
  its own template, which `user dave logged out` then joins at 75%. Logins and logouts stay
  apart, as they should.
- **threshold-too-low**: at 40%, the same 50% match is enough, `in` and `out` merge into
  `user <*> logged <*>`, and two different events become one. Counting logins is now
  impossible.
- **threshold-too-high**: at 85%, even the `connected` lines (66%) and the two disk usage
  lines (80%) are kept apart. Every line is its own template, and nothing has been learned.
- **lengths-split**: `opened session for bob lee` has five tokens because the user name has
  a space in it. It goes to the `len 5` branch and can never meet `opened session for <*>`,
  so one event ends up with two templates. The lines whose first token is a number, `12
  requests queued ...`, are routed through `<*>` and do merge.

## Cost

Each line costs O(n) to route for n tokens, plus O(c · n) to compare it with the c templates
in its leaf. The tree keeps c small, so parsing is roughly linear in the size of the log, one
pass, with memory for the templates only. That is what makes the method usable online, on a
stream.

## Pitfalls

- **The threshold decides what counts as one event**, and no value is right for every log.
  Too low merges different events, too high splits one event into many. Tune it on a sample
  with known templates.
- **Variable-length fields break the length split.** Names, messages and paths with spaces
  give the same statement several lengths. Masking known patterns (numbers, addresses, quoted
  strings) before parsing, as most deployments do, removes most of these.
- **Early lines shape the templates.** A template is generalised only by the lines that join
  it. If the first line of an event has an unusual constant, later lines may fail to match.
- **The first token matters too much.** A statement that starts with a variable without
  digits, such as a user name, scatters across many branches.
- **This version is trimmed.** It routes by one token after the length, has no limit on the
  children of a node and does no masking; real deployments add all three. The mechanism of
  routing, comparing and generalising is the same.
- **Templates are not the code.** They are guesses from the data; when the source is
  available, matching log calls in the code is more exact.

## In practice

Log management and observability tools group lines into templates to show counts per event,
detect new or rare messages, and reduce storage by keeping each template once with its
variables. Drain and its successors are widely used for this, often with masking rules and
a merge step that joins templates that drift apart. The templates also make logs searchable
by structure, complementing a **Trigram index for code search**, and can be linked to spans in
**Traces and spans**.
