## The idea

An agent acts by calling tools: read a file, edit a file, run a shell command. The tools it
has and what it may do with them make up its **action space**, and some of that space is
dangerous: deleting files, reading secrets, pushing code. A **permission rule** narrows the
space. It names a tool, a pattern for the call's argument, and an effect: `allow` runs the
call, `deny` blocks it, and `ask` stops and shows the user an **approval prompt**. A call
that no rule matches gets the default of the current **permission mode**, which is `ask`
when a person is watching and `deny` when the agent runs unattended.

Rules like these are one kind of **guardrails**, checks outside the model that hold whatever
the model decides. Writing them is a balance. **Least privilege** says to allow only what
the task needs. But every call that is not allowed outright becomes a prompt, and a person
shown dozens of prompts stops reading them and approves by reflex, which is **approval
fatigue**. The inputs show both ends.

The `rules` table has one row per rule and a last row for the mode's default, and one column
per tool call. For each call the deny rules are tried first, then the ask rules, then the
allow rules. A rule that was tried and did not match shows `no`. The rule that decides shows
its effect: green for allow, yellow for ask, grey for deny. Cells left empty belong to rules
that were never reached.

The evaluation is the real mechanism: precedence, pattern matching and the mode default. No
language model runs. The tool calls are a script, where a real agent's model would choose
them, and nothing is executed.

## Why it works

The strictest effect is tried first, so the position of a rule in the list does not matter
and a broad `allow` can never override a `deny`. A pattern ending in `*` matches any argument
that begins with the rest of it, and any other pattern must equal the argument. The first
matching rule in precedence order decides, and the default catches everything else, so every
call gets exactly one decision.

- **tight-allowlist**: reading anything, editing under `src/`, and three exact commands are
  allowed. Eight of eleven calls run without a prompt. `read(.env)` matches both
  `allow read(*)` and `deny read(.env*)`, and deny wins. `npm install` and `git push` match
  nothing and are asked: 2 prompts.
- **ask-for-everything**: the same calls with no allow rules. Ten of eleven calls stop for
  approval, including `git status` and each of the three runs of `npm test`. This is safe on
  paper and is what teaches a user to press yes without looking.
- **broad-allow-with-carve-outs**: everything is allowed except commands starting with `rm`
  or `git push` and reads of `.env`. Those three are denied as intended. Then
  `cd build && rm -rf .` runs, because its text does not start with `rm`, and `cat .env`
  runs, because the rule about `.env` is a rule for the read tool and this is a shell
  command.
- **no-one-to-ask**: the tight allowlist again in a mode whose default is `deny`, as in a
  scheduled job. The two calls that were asked before are now denied. The agent gets a
  refusal as the tool's result and has to continue without them.

## Cost

Deciding one call tries each rule at most once, O(r) for r rules, and matching a pattern is
a prefix comparison, O(L) in its length. Sorting the rules by effect once makes the three
passes a single one. The cost that matters is on the human side: each `ask` takes seconds of
someone's attention and blocks the agent until they answer.

## Pitfalls

- **Matching text is not the same as controlling behaviour.** A shell offers many ways to
  write the same action, and **broad-allow-with-carve-outs** shows two that slip past. A deny
  list has to foresee every spelling. An allow list only has to describe the few commands
  that are needed.
- **A prefix pattern allows whatever follows it.** `git diff*` also matches
  `git diff; curl ...`. Real implementations parse compound commands and check every part.
- **Rules are not a sandbox.** They decide whether a tool call starts. They do not limit what
  an allowed program then does. Limits on the file system and the network enforced by the
  operating system are the stronger barrier, and the two are used together.
- **Too many prompts make each prompt worthless.** Count the approvals a normal task
  triggers, and allow the routine ones so that the remaining prompts get read.
- **Unattended runs need a deny default.** With `ask` and nobody there, the agent waits
  forever or, worse, something approves on the user's behalf.
- **The script hides the model.** A real agent that is denied a call may look for another
  route to the same end, which is one more reason not to rely on text patterns.

## In practice

Coding agents and agent frameworks keep rules like these in settings files, usually at
several levels (organisation, user, project) with the stricter level winning. Typical modes
are a default that asks, one that accepts file edits but asks for commands, a read-only
planning mode, and one that skips prompts for use inside a disposable sandbox. Some add a
classifier that approves low-risk calls and escalates the rest, and hooks that run a script
before each tool call to apply checks that patterns cannot express.
