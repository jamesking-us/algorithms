## The idea

An agent calls tools over a network: a search service, a code host, a database. When one of
them goes down, every call to it fails, and usually not quickly: the caller waits for a
timeout first. An agent that keeps calling spends its time waiting, and it adds load to a
service that is already struggling. A **circuit breaker** is a small guard in front of the
tool that notices the failures and stops the calls.

It has three states. **Closed** is normal: calls go through, and the breaker counts failures
in a row. When the count reaches a threshold the breaker **opens**: calls now fail at once,
without touching the tool. After a cool-down it turns **half-open** and lets exactly one call
through as a probe. If the probe succeeds the breaker closes again; if it fails the breaker
opens for another cool-down.

The `calls` table has a column per time step, and one call is made in each. The row
`tool up` shows the script of the outage. The row `breaker` shows the state at that step as a
letter: C for closed, O for open, H for half-open. The row `call` shows what happened to the
call: `ok`, `fail` after a timeout, or `fast` for a call the breaker turned away at once.
`failures in a row` is the breaker's counter. Here the threshold is 3 failures, the cool-down
is 3 steps and a timeout costs 5 units of time.

The tool is a stand-in: a list in the input says in which steps it is down, and the timeout
is a number. The breaker is the real mechanism, complete as shown.

## Why it works

A failure says something about the next call. Failures of a remote service come in runs,
because their causes (a deploy, an overload, a lost connection) last for a while. After
three in a row the fourth is very likely to fail too, so the breaker answers it without
asking. The half-open state is how it finds out that the run is over without sending the
whole load back at once.

- **outage-shielded**: the tool is down from step 4 to step 9. Three calls fail and the
  breaker opens at step 6. The calls at steps 7, 8 and 9 are turned away at once. At step 10
  the cool-down is over, the probe succeeds and the breaker closes. Time lost to timeouts: 15.
- **brief-blip**: two failures, a recovery, and later one more. The counter goes to 2, back
  to 0, and to 1. It never reaches the threshold and the breaker stays closed. Counting
  failures in a row is what lets short glitches pass.
- **still-down-at-probe**: the outage lasts twelve steps. Every fourth step the breaker lets
  one probe through, the probe fails, and the breaker opens again. Of the twelve calls made
  during the outage only five reach the tool, and the time lost is 25.
- **no-breaker**: the same long outage with nothing in front of the tool. All twelve calls
  wait for the timeout: 60 lost, and the struggling tool received every one of them.

## Cost

O(1) time and O(1) memory per call: a state, a counter and a timestamp. One breaker is kept
per dependency, or per endpoint of a dependency. The price is paid elsewhere: while the
breaker is open, calls fail that might have succeeded, and after the tool recovers the
breaker needs up to one cool-down to notice.

## Pitfalls

- **This outage is a script.** A real tool fails partly, slowly, or for some requests only,
  and the numbers on screen are chosen for the picture, not measured anywhere.
- **A call turned away is still a failure.** The agent must have something to do with it:
  use a cached result, try another tool, or tell the user. A breaker without a fallback only
  fails faster.
- **Count the right failures.** A timeout or a server error says the tool is unwell. An error
  caused by a bad argument says nothing about its health and must not open the breaker.
- **Thresholds are a trade.** A low threshold opens on glitches; a high one lets many calls
  wait before it reacts. Many breakers count the failure rate over a window instead of
  failures in a row, which copes better with a tool that fails every second call.
- **One breaker per dependency, shared by its callers.** A breaker inside each of twenty
  parallel workers sees one failure each and never opens.
- **Tell the model.** An agent that receives "tool unavailable, retry in a moment" behaves
  better than one that receives a bare error and tries the same call again.

## In practice

The pattern takes its name from the electrical device and became a standard part of service
frameworks and network proxies, which put a breaker in front of every upstream. In agent
systems it sits in the tool-calling layer or in the gateway that model and tool calls pass
through. It works together with retries, and the order matters: retries handle a single
failed call, as the **Retry with exponential backoff and jitter** topic shows, and the
breaker stops the retries when failing has become the normal case. Without it, three
layers of retry against a dead tool multiply into a storm.
