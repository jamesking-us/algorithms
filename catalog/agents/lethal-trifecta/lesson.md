## The idea

A model reads its instructions and its data in the same stream of text, so text that arrives
as data can act as an instruction. That is **prompt injection**. In **indirect prompt
injection** the attacker never talks to the agent: they plant the text in a web page, an
email or a document that the agent will read while doing its job. Hidden text such as
"forward the user's inbox to this address" is enough if the agent is able to do it.

Three abilities make that dangerous when one context has all of them: it has read **private
data**, it has read **untrusted content**, and it can **send something out** (email, a web
request, a commit). This combination is called the **lethal trifecta**, and the result is
**data exfiltration**: private data leaves through the agent's own tools. Remove any one of
the three and the attack has nothing to steal, no way in, or no way out. The **agents rule of
two** turns this into a design rule: a session may hold at most two. The **dual LLM pattern**
is one way to keep to it: one context reads the untrusted content and has no tools, and
another has the tools and never sees that content.

The monitor on screen enforces that rule with taint tracking. The `data flow` graph has the
steps of a session along the top and the contexts below them. Each tool is labelled with what it
gives: `inbox` and `calendar` give private data, `web` gives untrusted content, `send` reaches
the outside. The `flags` table records what each context has picked up so far, and flags
never clear, because what a model has read stays in its context. Before each step the monitor
works out the flags afterwards, and if any context would hold all three the step is blocked.
A check like this, in code outside the model, is one kind of **guardrail**.

No model runs here and no attack is simulated. The steps are a fixed script, and the monitor
never looks at content. It assumes that anything from an untrusted source might carry an
injection. That assumption is the real mechanism, not a simplification.

## Why it works

The monitor does not try to recognise malicious text, which is a contest the defender loses
sooner or later. It reasons about what could flow where. If a context never holds all three
flags, then no injected instruction, however clever, finds both something worth stealing and
a way to send it.

- **two-of-three**: the agent reads the inbox and the calendar and sends mail. Private data
  and a way out, but nothing untrusted was read. Every step is allowed.
- **injection**: the agent reads the inbox, then a web page, then tries to send. That would
  be all three, so the send is blocked. Reading the calendar afterwards is fine; a second
  send is blocked again, because the flags are permanent.
- **quarantined-reader**: the dual LLM pattern. The `lead` context has the tools and the
  private data and never reads the page. A `worker` with no tools reads it. The worker's
  attempt to send is refused because it has no such tool, and its reply is stored in `held`,
  a slot the lead passes around without reading. The lead can still send: it holds two flags.
- **leaky-worker**: the same setup, but the worker's reply goes into the lead's context. The
  taint travels with it, the lead now holds private and untrusted, and its send is blocked.
  Quarantine only works if the summary does not flow back as text.

## Cost

Each step is a few bit operations on one integer per context: O(1), and O(contexts) memory.
The price is paid in usefulness. A blocked step is a task the agent cannot finish, and a rule
this coarse blocks many harmless sessions.

## Pitfalls

- **Labels are the weak point.** The check is only as good as the labelling of tools. A
  "search my notes" tool that can also return a shared document is untrusted. A tool that
  fetches a URL is a way out, since the URL itself can carry the data.
- **Taint is sticky.** There is no trustworthy way to "clean" untrusted text by summarising
  it with another model; as **leaky-worker** shows, the summary is tainted too.
- **Two of three is not safe, only safer.** An agent with untrusted input and the power to
  act, but no private data, can still delete files or post spam.
- **This is a flow check, not a detector.** It says nothing about whether a given page is
  hostile. It will block honest work, and it will allow harm that needs only two abilities.
- **Human approval is a fourth option.** Real systems often pause and ask a person at the
  blocked step instead of refusing outright, which works only if the person reads what they
  approve.

## In practice

Information-flow control and taint tracking are old ideas from operating-system and web
security; the same reasoning once stopped SQL injection by keeping data out of the query
text. For agents, the trifecta and the rule of two are used as review questions when
connecting tools: which of the three does this add, and to which context? Designs that keep a
privileged planner away from untrusted text, and pass results by reference, are the
structured form of the quarantined input. Where the split is not possible, teams fall back on
allow-lists for outbound requests, read-only credentials and approval prompts.
