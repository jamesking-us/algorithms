## The idea

A web page a program fetched, a form field, a file someone uploaded: none of these should
decide what command the program runs. **Taint tracking** checks that they cannot. It needs
three lists.

- **Sources** return data an attacker may control. Here: `fetch`.
- **Sinks** are calls that act, and must not receive such data. Here: `shell` and `send`.
- **Sanitisers** make data safe for a sink. Here: `quote`.

What a source returns is marked **tainted**. The mark then follows the data. `b = a` copies
it. `c = 'echo ' + a` is tainted if either part is. A call to an unknown function is
assumed to pass taint from its arguments to its result. A sanitiser returns a clean value
whatever went in. When a tainted value arrives at a sink, that is a **flow**, and it is
reported with the lines it passed through.

On screen the table `code` has a row for every line and a column for every variable. As the
analysis reads the program from top to bottom, without running it, it writes `S1` into a
cell when the variable may hold data from the first source call, or `ok` when it is clean.
Both arms of an `if` are followed and what either leaves tainted stays tainted afterwards.
A call to a helper function is followed into the function's body with the taint of the
actual arguments. Each reported flow becomes a row of the table `flows`, and its route is
marked "On a reported flow" in the code.

After the analysis, the program is executed once for real, to compare. The column `ran`
ticks the lines that ran, and the column `in the run` says whether each reported flow
actually happened.

The analysis is the real technique on a toy language: assignments, joining of text, calls
and `if`, given as a syntax tree with no parser. The source, the sinks and the sanitiser do
nothing here. `fetch` contacts no network and `shell` runs no command; only their names
matter.

## Why it works

The analysis over-approximates. Every rule errs towards "tainted": unknown functions pass
taint on, and after a branch the union of both arms is kept. So if any execution moves data
from a source to a sink through these statements, the mark moves with it and the flow is
reported. The price is the reverse error: a reported flow may be impossible.

- **direct-flow**: `page` is fetched, `title` is taken from it by the unknown function
  `first_line`, and `cmd` is built from `title` and passed to `shell`: flow, lines
  1 > 3 > 6 > 7. On the way, `hello` is built from clean text and sent, and nothing is
  reported for it. Taint is about where data came from, not about which call is dangerous.
- **sanitiser**: `safe = quote(page)` is clean, so the `shell` call on line 4 is fine. But
  line 5 builds `note` from the raw `page`, and that reaches `send`. Sanitising one copy
  does not clean the others.
- **helper-function**: `wrap` is called twice. With `'hi'` its result is clean; with `page`
  its parameter `s`, its local `r` and its result are tainted. The route in `flows` passes
  through the function's lines. Analysing the body once per call keeps the two calls apart;
  merging them would have tainted `hello` as well.
- **false-alarm**: `mode` is 0, so the arm that puts `page` into `cmd` never runs. The
  analysis does not evaluate conditions, reports the flow anyway, and the real run shows
  "no" beside it: the price of never missing one.

## Cost

One pass over the statements, with each variable carrying a set of source labels: O(n · s)
for `n` statements and `s` source calls. Following a helper into its body at every call
multiplies the work by the depth of the call chain, and does not terminate on recursion,
which this page rejects. Real tools summarise each function once ("result is tainted if
argument 1 is") and reuse the summary.

## Pitfalls

- **Implicit flows are not tracked.** `if secret == 1: x = 'a' else: x = 'b'` copies
  nothing, yet `x` reveals the secret. Following only assignments misses this, here and in
  most tools.
- **The lists are the specification.** A sink missing from the list is never checked, and a
  function wrongly listed as a sanitiser silently hides real flows. `quote` is safe for a
  shell and useless for a database query; real tools track what a value was sanitised
  *for*.
- **False alarms cost trust.** A tool that reports many impossible flows gets ignored.
  Evaluating simple conditions, as the real run does for `mode == 1`, removes some.
- **One run proves little.** The run at the end confirms flows that happened on this input.
  A "no" there means "not this time".
- **Text is not modelled.** The analysis here never looks inside a string, so it cannot
  tell that a sanitiser was applied to the wrong part.
- **Names only.** `fetch`, `shell`, `send` and `quote` are labels in a toy language. Nothing
  is fetched, executed or escaped on this page; the analysis and the one run are real, the
  functions they talk about are not.

## In practice

Perl has had a taint mode since the 1990s, and static taint analysis is the core of most
security scanners for web code: the injection classes (SQL, shell, path, cross-site
scripting) are all "untrusted input reached a sink unsanitised". The static form runs in
code review; the dynamic form, which tracks marks during real execution, runs in browsers
and test suites.

The same idea protects an agent built on a language model from **prompt injection**. A tool
result, such as a fetched web page or an incoming email, is a source: its text may contain
instructions written by an attacker. A tool that acts, such as sending a message or running
a command, is a sink. If the arguments of the acting call were derived from the untrusted
result, that is a flow, and the harness should block it or ask the user. The model itself
cannot be relied on to tell data from instructions, so the check has to sit outside it, as
it does here.
[Lethal trifecta check](../../agents/lethal-trifecta/) applies exactly this to the three
ingredients of data theft, and [Permission rules](../../agents/permission-rules/) is where
the decision to block is enforced.
[Dataflow analysis](../../developer-tools/dataflow-analysis/) is the general framework this
is an instance of.
