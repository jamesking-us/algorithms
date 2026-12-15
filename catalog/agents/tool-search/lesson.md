## The idea

An agent can only call the tools it has been told about. Each one is described to the model
by a **tool definition**: a name, a sentence or two on what it does, and a schema for its
arguments. The definitions sit in the context on every request, used or not. Connect an agent
to a few services and it has hundreds of tools, whose definitions crowd out the conversation
and make the choice between similar tools harder. That is **tool bloat**.

**Tool search** keeps one small tool in the context, the search tool, and leaves the
catalogue outside. When a task needs a capability the agent searches the catalogue and only
the definitions of the best matches are loaded. This is **progressive disclosure**, showing a
short description first and the full detail on demand, and it is one case of **just-in-time
context**: holding a cheap reference to information and fetching the content when it is
needed.

The `catalogue` table has one row per tool. The `tokens` column is the size of its
definition, and each task column fills with the number of words the task shares with that
tool's name and description. The two best scores above zero are loaded: purple for the tool
the task needs, green for another one. If the needed tool is not loaded its cell goes grey.
`context tokens` and the chart compare, task by task, the cost of having all definitions up
front with the cost of the search tool plus what it loaded.

The real mechanism on screen is the scoring, the choice of the top two and the token
accounting. No language model runs. A real agent's model writes the search query and may try
again with other words when a search comes back empty. Here the task's own wording is the
query and there is one attempt. Each task also names the tool it needs, so that the result
can be checked. Matching counts whole words that are equal. Definition sizes are illustrative
numbers, and the search tool's own definition is put at 100 tokens.

## Why it works

Most tasks need a few tools out of many, so the definitions loaded for one task are a small
part of the catalogue. Loading everything costs the sum of all definitions on every task.
Searching costs the search tool plus `top_k` definitions, whatever the size of the catalogue.
What is given up is certainty: a tool that is in the context can always be chosen, but a tool
behind a search is only found if the query and its description have words in common.

- **search-finds-it**: ten tools, 1190 tokens of definitions. Each task is worded like the
  description of the tool it needs, the right tool is loaded every time, and three tasks cost
  1030 tokens instead of 3570.
- **wording-misses**: the same catalogue. "draw a picture of monthly sales" shares no word
  with "render a bar or line chart from a table", so nothing is loaded. "look up orders in
  the customer table" shares only `table`, with the chart tool, so the wrong definition is
  loaded. One task of three gets its tool. The total, 680 tokens, is the lowest of all the
  inputs, because loading nothing is cheap.
- **better-descriptions**: the same tasks after the two descriptions are rewritten with the
  words people use ("draw", "picture", "look up", "table"). All three tasks get their tool,
  for 1020 tokens against 3630.
- **small-catalogue**: three tools, 280 tokens. Search costs 750 against 840 up front, a
  saving of about a tenth that is paid for with an extra step on every task.

## Cost

Scoring one query against t tools with w words each is O(t · w) comparisons with a word set
(the lists here make it O(t · w · q) for a query of q words, which is fine at this size), and
picking the best k is O(t log t) with a real sort. In context tokens, loading up front costs
the whole catalogue per request, O(t), and search costs O(k). Search adds one model round
trip per lookup, and the loaded definitions stay in the context afterwards.

## Pitfalls

- **Descriptions are the index.** A tool is found through the words in its name and
  description. Vague or jargon-only descriptions hide tools, as **wording-misses** shows, and
  rewriting them is the fix.
- **A low token count is not success.** The cheapest run here is the one that failed two
  tasks. Measure whether the right tool was loaded as well as the tokens spent.
- **Word overlap is a crude matcher.** It misses synonyms and counts a shared common word
  like `table` as evidence. Real tool search uses ranking functions that weight rare words
  more, or embeddings, and the model can search again with other words.
- **The stand-in query flatters or hurts.** A model would rephrase "draw a picture" as
  "chart" on a second attempt. The single literal query here shows the failure, not how often
  it happens.
- **Small catalogues do not need it.** With a handful of tools the search tool and the extra
  step cost about as much as they save.
- **Tools that are always needed should stay loaded.** Searching for the file-reading tool on
  every task is wasted effort.

## In practice

Agent platforms that connect to many external tool servers offer this in some form: tools
are marked as deferred, a search tool takes a keyword or a pattern, and matching definitions
are added to the context for the rest of the session. The same pattern appears elsewhere in
agent design. Skill and instruction files are listed by a one-line summary and read in full
only when relevant, and agents keep file paths and queries in the context in place of file
contents. Another way to keep tool results and definitions out of the context is to let the
model write code that calls the tools inside a sandbox and returns only the final answer.
