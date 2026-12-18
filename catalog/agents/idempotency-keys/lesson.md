## The idea

A client sends a request and hears nothing back. Either the request never arrived, or it
arrived, was carried out, and the reply was lost on the way. From the client's side the two
look the same, and the only useful thing it can do is send the request again. If the request
was "read this file", nothing is harmed. If it was "pay 50", "send this email" or "create
this ticket", the second attempt may do it a second time.

An **idempotency key** makes the retry safe. The client makes up a unique key for the
operation, once, and sends the same key with every attempt. The server keeps a table of the
keys it has seen with the result of each. A request whose key is in the table is answered
from the table and the work is not repeated.

Three tables are on screen. `attempts` is what the client did: when, with which key, what the
server did with it (`act` carried it out, `same` answered from the key table, `wait` made it
wait for a request still running, `clash` refused it) and the reply the client got: a receipt
number, `lost`, or `err`. `key table` is the server's memory: for each key the amount, the
receipt and the time the key expires. `ledger` is the side effect itself, one row for every
charge really made, and `charged in total` adds them up.

The client, its timing and the lost replies are a script in the input, and the payment is a
row in a table. The server's handling of keys is the real mechanism.

## Why it works

The retry cannot be prevented, so the duplicate has to be recognised. Only the client knows
that two requests are the same operation, and the key is how it says so. The server's part
is to record the key and the result together with the effect, so that "have I done this?"
always has a definite answer.

- **lost-reply**: operation 1 is sent without a key. Its reply is lost, the client retries at
  time 5, and the server, which cannot know better, charges again: the ledger has two rows
  for one payment. Operation 2 carries the key `k2`. Its reply is lost too, but the retry
  finds `k2` in the table and gets receipt 103 back with no new charge.
- **key-reused**: the client sends a payment of 70 under the key `k1`, which it had already
  used for a payment of 50. The server compares the request with the one stored and refuses
  it. Answering with the old receipt would have told the client that a payment was made
  which never was.
- **key-expired**: keys are kept for 10 time units here. A retry at time 6 is recognised. A
  retry at time 20 finds the key gone, counts as a new request, and is charged again.
- **concurrent-duplicates**: a charge takes 4 time units, and the duplicate arrives after 1,
  while the first request is still running. The key is in the table already, because it was
  recorded when the work began. The duplicate waits and receives the first request's result.

## Cost

One table lookup and one insert per request: O(1) with a hash table. The table grows by an
entry for every operation and must hold the stored reply, which is why keys expire. The
expiry time is the real cost decision: it must be longer than the longest time a client
might go on retrying, and memory grows with it.

## Pitfalls

- **One key per operation, not per attempt.** A client that makes a fresh key for each retry
  has no protection at all. For an agent this means the key must come from the harness (for
  example from the run and the step number), not be invented again each time the model
  repeats a tool call.
- **Record the key and do the work atomically.** If the server charges and then crashes
  before storing the key, the retry charges again. The key and the effect belong in one
  transaction, or the key is recorded first as "in progress".
- **Compare the request, not only the key.** The second input shows why. Servers store a
  hash of the arguments beside the key.
- **Expiry reopens the hole.** The third input is the mechanism working as designed, and
  still a double charge.
- **A stored failure is replayed too.** Decide whether a request that failed should give the
  same error on retry or be allowed to run again; both choices are in use.
- **The script is not a network.** Real losses, delays and reorderings are less tidy than
  four attempts in a table, and the times on screen are not measurements.

## In practice

Payment and ordering APIs accept an idempotency key with every request that changes
something, usually in a header, and keep the keys for a limited time. Message queues that deliver
"at least once" lean on the same idea: the consumer remembers the identifiers of the messages
it has handled. Agents need it more than most clients, because they retry on every level: the
model repeats a call it thinks failed, the harness retries on a timeout, and a workflow that
recovers from a crash replays its steps. The **Durable execution** topic shows that replay;
it is safe only when each step that touches the outside world is either read from the log or
carries a key the other side will recognise.
