## The idea

When agents act on a codebase and on production systems, someone will later ask who did
what: which agent pushed this commit, with whose approval, after reading which files. The
record that answers is an **audit log**, and for questions of **code provenance**, where a
piece of code came from and what produced it, the log is the evidence. Evidence is only
useful if it cannot be quietly edited, and an ordinary log file can be: anyone with write
access can change a line, and nothing shows it.

A hash chain makes changes detectable. Each record stores the hash of the record before it,
and its own hash is computed over that stored hash together with its content. The `log` table
shows the three parts of every record: `previous hash`, the `record`, and its `hash`.
Verifying is a walk from the top: check that each record's `previous hash` equals the hash
of the row above, and that recomputing its own hash gives the stored value. Rows turn green
as they verify. A copy of the last hash, the head, is kept somewhere the log's writer cannot
reach.

The chain and the walk are the real mechanism. The hash is a stand-in: 32-bit FNV-1a, folded
to 16 bits so that four hex digits fit in a cell. It is not a cryptographic hash. A real log
uses one such as SHA-256, for the reason given under Pitfalls. The records are invented, and
each is cut down to one word for an action an agent took: read, edit, skip (the tests), push,
ship, done.

## Why it works

A record's hash depends on its content and on the previous hash, which depends on the record
before, and so on back to the start. So the head hash depends on every byte of the log.
Change any record and one of two things is true: its stored hash no longer matches its
content, or the hash was recomputed and the next record's back-pointer no longer matches.

- **intact**: six records, nothing changed. Every link verifies and the last hash equals the
  copy kept elsewhere.
- **edited-record**: someone changes record 3 from "skip" to "test". Its content no longer
  produces its stored hash. Records 1 and 2 are trusted; nothing from 3 on is.
- **edited-and-rehashed**: the editor also recomputes the hashes of records 3 and 4. Now
  records 3 and 4 look fine by themselves, and the walk only stops at record 5, whose
  back-pointer still holds the old hash of 4. The break moved two rows down. It did not go
  away, but it no longer points at the record that was changed.
- **rewritten-to-the-end**: the editor recomputes everything from record 3 to the end. Every
  link checks. Only the head hash exposes it: it differs from the copy kept elsewhere.

## Cost

Appending is one hash of a short string: O(1) per record, plus one stored hash. Verifying the
whole log is O(n). Proving that a single record belongs to a long log also takes O(n) with a
plain chain; a hash tree (Merkle tree) over the records brings that down to O(log n), which
is why large transparency logs use trees.

## Pitfalls

- **This hash is not secure.** With 16 bits there are only 65,536 possible values, so an
  editor can try variations of a record until one has the same hash, and the chain would
  verify. FNV-1a at any width is not built to resist that. Tamper evidence rests entirely on
  it being infeasible to find such collisions, which needs a cryptographic hash with a long
  output.
- **The chain alone proves nothing.** **rewritten-to-the-end** verifies perfectly. Someone
  who can rewrite the whole log can rewrite the whole chain. The head hash must be published,
  signed, or stored with a party the writer does not control.
- **The walk finds where the chain breaks, not what was edited.** In
  **edited-and-rehashed** the changed record shows as verified. Treat everything after the
  last anchored point as suspect.
- **Tamper-evident is not tamper-proof.** The log can still be deleted or truncated. Detecting
  truncation again needs the anchored head and a record count.
- **A faithful log of false entries is still false.** The chain protects records after they
  are written. It says nothing about whether the agent reported honestly at the time.

## In practice

Git is a hash chain: each commit names its parents by hash, so a branch tip vouches for its
whole history, and signed commits and tags play the part of the anchored head. Certificate
transparency logs and software supply-chain logs use Merkle trees so that anyone can check
that an entry is included and that the log only ever grows. Agent platforms apply the same
construction to their action logs, recording each tool call, approval and commit, and
periodically anchoring the head hash outside the system that writes the log.
