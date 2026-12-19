## The idea

An agent that hands work to a subagent should hand over only the authority the subtask
needs. A **capability token** is a bearer credential: whoever holds it may do what it allows.
A token **with caveats**, in the style of macaroons, can be narrowed by its holder without
asking the service that issued it, and can never be widened.

The token is an identifier, a list of caveats and one signature, built as a chain:

1. The service signs the identifier with a **root key** that only it knows.
2. Each caveat is signed with the **previous signature as the key**. The new signature
   replaces the old one in the token.

Adding a caveat needs only the current signature, which the holder has. Removing one would
need the signature from before it, which the token no longer carries. To check a request the
service, which knows the root key, recomputes the whole chain from the identifier and the
caveats it is shown, compares the result with the token's signature, and then requires every
caveat to hold for the request.

The `token` table has the identifier in its first row and one caveat per row below it. The
`chain` column is the signature after each step, as the holders built it. For each request the
`service` column is the service's own recomputation, and the `check` column says whether each
caveat **Holds** or **Fails**. The caveats understood here are `path` (the request's path must
start with the prefix), `op` (the operation must match) and `expires` (the request time must
be earlier); any other caveat fails.

The chaining and the caveat checks are the real mechanism. The signature is a stand-in: a
keyed hash built from 32-bit FNV-1a and shown folded to four hex digits, where a real token
uses HMAC with a cryptographic hash. FNV-1a is not secure, and this one could be forged.

## Why it works

Each signature is a keyed hash of the previous one, so the last signature commits to the
identifier and every caveat in order. Changing, reordering or removing a caveat changes what
the service computes, and without the root key nobody can produce a matching signature for
the altered list. Adding caveats only ever adds conditions, and every one must hold, so
authority can only shrink as the token is passed on.

- **narrowed-token**: the service limits the token to `/projects/`, the agent adds `op read`
  and `expires 50`, and a subagent adds `path /projects/docs/`. Reads of two files under
  `/projects/docs/` at times 20 and 30 are inside every limit: the chains agree and all four
  caveats hold.
- **dropped-caveat**: a write fails `op read`. The holder then deletes that caveat and tries
  again. The service's chain now ends in `c620` while the token carries `8090`, so the
  request is denied before any caveat is looked at. Deleting `expires 50` to read at time 60
  fails the same way.
- **expired**: the same read is allowed at times 20 and 49 and fails `expires 50` at time 50,
  since the request must come strictly before the expiry. A short expiry limits the damage if
  a token leaks.
- **outside-prefix**: a subagent adds `path /`, hoping to widen the token. It cannot: the
  earlier prefixes still apply, so `/projects/src/main.c` fails the agent's
  `path /projects/docs/` and `/secrets/key` fails both prefixes.

## Cost

Adding a caveat is one keyed hash. Checking a token with c caveats is c + 1 hashes and c
caveat checks, each linear in the caveat's length. The service stores only its root key, not
the tokens it has issued, so checking needs no database lookup.

## Pitfalls

- **A bearer token is as good as whoever holds it.** Anyone who copies it can use it. Keep
  expiry short, add the narrowest caveats possible, and never put tokens in logs or prompts
  that other parties can read.
- **The service must understand every caveat**, and must fail any it does not, as this one
  does. Ignoring unknown caveats would turn a restriction into nothing.
- **Revocation is not built in.** The service keeps no list of tokens, so cancelling one
  early needs an identifier blocklist or rotating the root key.
- **The hash here is not secure.** It is a stand-in so the chain can be shown with short
  numbers. Real implementations use HMAC-SHA-256 and compare signatures in constant time.
- **Caveats limit what a request may ask, not what the service does with it.** A
  `path /projects/docs/` caveat is only as good as the service's path handling: `..`
  segments and symbolic links must be resolved before the prefix test.

## In practice

Macaroons were designed for cloud services that delegate access between components, and the
pattern now shows up in agent systems where an orchestrator hands narrowed credentials to the
tools and subagents it starts. It complements **Permission rules**, which decide what one agent
may attempt, and the **Lethal trifecta check**, which describes when an agent's access becomes
dangerous. A **Tamper-evident audit log** uses the same chaining idea to make a log tamper-evident.
