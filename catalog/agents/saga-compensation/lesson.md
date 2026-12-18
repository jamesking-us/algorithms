## The idea

An agent's job often spans several systems: create a branch in the code host, open a pull
request, post a comment, update a ticket. A database would wrap such a sequence in a
transaction, so that either all of it happens or none. There is no transaction across
separate services. If the fourth step fails, the first three have already happened and are
visible to everyone.

A **saga** is the pattern for that situation. Every step is paired with a **compensation**:
another action that undoes its effect. The steps run in order. If one fails, the saga runs
the compensations of the steps already done, in reverse order, and ends with the systems
back where they started, or as near as can be.

The `saga` table has a row per step with its state (`done`, `fail`, `undo` once compensated,
`kept` if it could not be undone, `help` if its compensation never succeeded), a column
`effect` that is 1 while the step's effect exists in the world, and the number of
compensation attempts. The `log` table lists every call in the order it was made, with its
result.

The services are stand-ins. A step sets a flag, its compensation clears the flag, and the
input says which calls fail and how. The order of the steps, the reverse order of the
compensations, the retries and the handling of a step that cannot be undone are the real
mechanism.

## Why it works

Undoing in reverse order respects dependencies: the comment was posted on the pull request,
so the comment goes before the pull request, and the pull request before the branch it came
from. Each compensation then finds the world as its step left it.

A compensation is a call to a remote system and can fail like any other. It can also work
and lose its reply. The saga cannot tell these apart, so it retries, and that is safe only
if the compensation is **idempotent**: running it on a step that is already undone must
succeed and change nothing.

- **all-steps-succeed**: four steps, four effects, nothing to undo.
- **failure-at-step-four**: "update ticket" fails. The log continues with "delete comment",
  "close pull request", "delete branch", and every `effect` returns to 0.
- **compensation-retried**: "delete comment" works but its reply is lost. The `effect` is
  already 0 when the saga runs it again, and the second run succeeds. "close pull request"
  fails outright once and succeeds on the second try.
- **irreversible-step-last**: "email the customer" has no compensation; a sent email cannot
  be unsent. It is the last step. The failure comes before it, the email never goes out, and
  everything else is undone.
- **irreversible-step-early**: the same email placed second. The saga fails at step four
  and undoes what it can, but the email stays sent: the customer has been told about a
  change that no longer exists. The step is marked `kept` and the saga ends inconsistent.

The last two inputs give the rule for ordering. Put every step that can be undone first, the
step that cannot be undone after them, and after it only steps that can be retried until they
succeed. Once the irreversible step is done the saga can only go forward.

## Cost

A saga of n steps makes n calls when all goes well, and up to n more, times the retries
allowed, when it has to undo. It must also keep a durable record of how far it got, or a
crash in the middle leaves effects that nothing remembers to undo. The larger cost is in the
guarantees. A saga has no isolation: between a step and its compensation, other people and
other agents see the branch, the pull request and the comment, and may act on them.

## Pitfalls

- **A compensation is not a rollback.** Closing a pull request leaves a closed pull request,
  and the notifications it sent stay sent. Compensation restores the meaning, not the exact
  earlier state, and some things have no compensation at all.
- **Compensations must be idempotent**, and must cope with a step that never took effect: a
  step that timed out may or may not have happened, and its compensation is run either way.
- **A compensation can fail for good.** After the retries run out, the saga must stop and
  hand the clean-up to a person, with the log. Retrying for ever is worse.
- **The services here are flags in a table.** Real compensations fail in ways a script does
  not: the pull request was merged by someone meanwhile, or the branch has new commits.
- **Agents choose their steps as they go.** A workflow can declare its compensations in
  advance; an agent improvising with tools cannot. The harness has to record an undo for
  each action as it is taken (a checkpoint of the files, the identifier of the thing
  created), and ask for approval before an action that has none.
- **Do not hide the intermediate states and hope.** If others must never see a half-finished
  action, a saga is the wrong tool.

## In practice

Sagas were described for long-lived database transactions and became the usual way to keep
a business action consistent across services: an order that reserves stock, takes payment
and books shipping, with a refund and a release of the stock as compensations. Workflow
engines run them, storing the saga's progress so that it survives a crash; the **Durable
execution** topic shows that log. The alternative that does give all-or-nothing is the
**Two-phase commit** topic in the systems module: it asks every participant to promise
first and commit second, which needs their cooperation and holds their locks while it runs.
Sagas ask less of the participants and give a weaker guarantee in return.
