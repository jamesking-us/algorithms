## The idea

An API key pasted into a config file "just for now" and then committed is **secrets
leakage**: once it is in the repository's history, everyone with read access has it, and
removing the line later does not remove it from the history. Agents make this more likely,
not less. They read environment files, copy working examples, and commit quickly.

The defence is to look before the commit exists. A **pre-commit hook** is a script the
version-control system runs on the staged changes; if it exits with an error the commit is
refused. Secret scanning is one of the checks it runs, and it is a small piece of **static
analysis**: it reads the text of the change without running anything.

The scanner here applies two rules to each token of each line. A token that starts with a
known **prefix** is flagged, because many kinds of key announce themselves that way. A token
that is long and has high **Shannon entropy** is flagged, because random keys spread their
characters evenly while words and identifiers reuse a few. The `line` view shows the line
being scanned with the current token outlined. Every token of at least 16 characters gets a
row in the `candidates` table: its length, how many distinct characters it uses, its entropy
in bits per character, whether a prefix matched, and whether it is flagged. Flagged tokens
turn grey in the line. Long tokens are cut short in the row labels.

All of this is the real mechanism, with no model involved. The inputs are invented, and
every "secret" in them is fake, written to look like a key.

## Why it works

For a token in which each character c makes up a share p(c), the entropy is the sum of
−p(c) · log2 p(c). It is the average number of bits needed per character. A token of n
different characters reaches the maximum, log2 n; repetition pulls it down. A 20-character
random key drawn from letters and digits scores a little over 4. English text scores about 3
over a word or two, because of repeated letters.

- **leaked-key**: one key is caught by its prefix (the table shows 4.25 bits, but the prefix
  alone was enough). A second, unmarked 20-character key uses 20 different characters, scores
  4.32 and is caught by entropy. "internationalization" is 20 letters and scores 2.95: passed.
- **false-positive**: a commit id, a request id and a file path. All three are over 16
  characters and score 3.92, 3.88 and 4.24, above the 3.8 threshold. All three are flagged
  and none is a secret. Hex digits alone can reach 4 bits per character, and an ordinary
  path with a file name in it scores higher still.
- **missed-password**: "hunter2hunter2hunter2" is long but repeats seven characters and
  scores 2.81, so it passes. A ten-character password is never examined at all because it
  is under the minimum length. Only the token with a known prefix is caught.

## Cost

One pass over the text. Each token is split, counted and scored in time proportional to its
length, so the scan is O(n) in the size of the change, with a fixed table of 128 counters.
Checking prefixes multiplies that by the number of prefixes, or not at all with a trie.

## Pitfalls

- **Entropy measures randomness, not secrecy.** Hashes, identifiers, encoded images, minified
  code and even file paths look random and are harmless; passwords chosen by people are
  secret and not random. **false-positive** and **missed-password** are both everyday
  results.
- **Thresholds trade one error for the other.** Raise 3.8 to 4 and the two ids pass, but so
  would many real keys written in hex. Lower it and long identifiers start to trip it.
  Scanners that flag too much get switched off.
- **Entropy depends on length.** A token of 16 characters cannot score above 4 however random
  it is. One threshold for all lengths and alphabets is crude; real tools use different
  thresholds for hex and for base64 text.
- **A hook can be skipped.** It runs on the developer's machine and can be bypassed with a
  flag. The same scan must run again on the server.
- **Catching the commit is not the end.** A secret that reached a shared history must be
  revoked and replaced. Deleting the line is not enough.

## In practice

Widely used scanners combine hundreds of patterns for specific key formats with an entropy
check as a fallback, plus allow-lists for known false positives. Code hosts run the same
scans on every push and, for some key formats, notify the issuer so the key can be revoked
automatically. For coding agents the hook is one of the guardrails that does not depend on
the agent's judgment: whatever the agent decides to commit, the scan runs.
