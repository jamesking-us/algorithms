// Circuit breaker: a guard in front of a tool that may be down. While closed it lets calls through and
// counts failures in a row; at a threshold it opens, and calls fail at once without touching the tool;
// after a cool-down it goes half-open and lets a single probe through, which closes it on success and
// opens it again on failure. The tool is a stand-in: a script says in which steps it is down, and a
// failed call costs a fixed timeout.
package circuitbreaker

import (
	"strconv"

	"algoviz"
)

const (
	closed   = "closed"
	open     = "open"
	halfOpen = "half-open"
)

const (
	toolRow     = 0 // the rows of the timeline
	breakerRow  = 1
	callRow     = 2
	failuresRow = 3
)

// flakyTool is a stand-in for calling a remote tool: it fails in every step the script marks as down, and
// otherwise in `flake` percent of calls.
func flakyTool(health []int, step, flake int, prng *algoviz.Prng) bool {
	if health[step] == 0 {
		return false
	}
	if flake > 0 && prng.NextInt(100) < flake {
		return false
	}
	return true
}

type breaker struct {
	t         *algoviz.Tracer
	threshold int // failures in a row that open the breaker
	cooldown  int // steps an open breaker waits before it lets a probe through
	state     string
	failures  int // in a row
	openedAt  int
}

func newBreaker(t *algoviz.Tracer, threshold, cooldown int) *breaker {
	b := &breaker{t: t, threshold: threshold, cooldown: cooldown, state: closed}
	t.Set("breaker", closed)
	return b
}

// allows: may a call go to the tool now? An open breaker turns half-open once the cool-down is over.
func (b *breaker) allows(now int) bool {
	if b.state == open && now-b.openedAt > b.cooldown {
		b.move(halfOpen)
	}
	return b.state != open
}

// record takes note of how a call that reached the tool ended.
func (b *breaker) record(succeeded bool, now int) {
	if succeeded {
		b.failures = 0
		if b.state == halfOpen {
			b.move(closed)
		}
		return
	}
	b.failures++
	if b.state == halfOpen || b.failures >= b.threshold {
		b.openedAt = now
		b.move(open)
	}
}

func (b *breaker) move(state string) {
	b.state = state
	b.t.Set("breaker", state)
}

// callTool makes one call in every step, through the breaker if there is one. It returns what happened to
// each call ("ok", "fail", or "fast" for a call the breaker turned away), how many calls reached the tool,
// how many of those failed, and the time spent waiting for failures.
func callTool(timeline *algoviz.Grid, t *algoviz.Tracer, b *breaker, health []int, flake, timeout int,
	prng *algoviz.Prng) ([]string, int, int, int) {
	var outcomes []string
	reached := 0
	failed := 0
	waited := 0
	failures := 0 // in a row, for the run without a breaker
	for step := 0; step < len(health); step++ {
		if b != nil {
			allowed := b.allows(step)
			state := b.state
			switch state {
			case closed:
				timeline.SetText(breakerRow, step, "C")
			case open:
				timeline.SetText(breakerRow, step, "O")
			default:
				timeline.SetText(breakerRow, step, "H")
			}
			if state != closed {
				if state == open {
					timeline.Mark(breakerRow, step, "frontier")
				} else {
					timeline.Mark(breakerRow, step, "active")
				}
			}
			if !allowed {
				outcomes = append(outcomes, "fast")
				timeline.SetText(callRow, step, "fast")
				timeline.Mark(callRow, step, "visited")
				continue
			}
		}
		succeeded := flakyTool(health, step, flake, prng)
		reached++
		t.Set("calls that reached the tool", reached)
		if succeeded {
			failures = 0
			outcomes = append(outcomes, "ok")
			timeline.SetText(callRow, step, "ok")
			timeline.Mark(callRow, step, "done")
		} else {
			failures++
			failed++
			waited += timeout
			outcomes = append(outcomes, "fail")
			timeline.SetText(callRow, step, "fail")
			timeline.Mark(callRow, step, "rejected")
			t.Set("time spent waiting", waited)
		}
		if b != nil {
			b.record(succeeded, step)
			failures = b.failures
		}
		timeline.Set(failuresRow, step, failures)
	}
	return outcomes, reached, failed, waited
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Tool is down")
	t.Legend("frontier", "Breaker open")
	t.Legend("active", "Half-open: one probe")
	t.Legend("done", "Served")
	t.Legend("rejected", "Failed after a timeout")
	t.Legend("visited", "Turned away at once")
	health := input.Get("health").Ints()
	steps := len(health)
	threshold := input.Get("threshold").Int()
	timeout := input.Get("timeout").Int()
	var columns []string
	for step := 0; step < steps; step++ {
		columns = append(columns, strconv.Itoa(step))
	}
	timeline := t.Table("calls", []string{"tool up", "breaker", "call", "failures in a row"}, columns)
	for step := 0; step < steps; step++ {
		timeline.Set(toolRow, step, health[step])
		if health[step] == 0 {
			timeline.Mark(toolRow, step, "target")
		}
	}
	var b *breaker
	if threshold > 0 {
		b = newBreaker(t, threshold, input.Get("cooldown").Int())
	}
	t.Set("calls that reached the tool", 0)
	t.Set("time spent waiting", 0)
	_, reached, failed, waited := callTool(timeline, t, b, health, input.Get("flake").Int(), timeout,
		algoviz.NewPrng(uint64(input.Get("seed").Int())))
	if b == nil {
		t.Note("With no breaker all " + strconv.Itoa(steps) + " calls reached the tool: " + strconv.Itoa(failed) +
			" failed, each after a timeout of " + strconv.Itoa(timeout) + ", " + strconv.Itoa(waited) + " in all")
	} else {
		t.Note("The breaker turned away " + strconv.Itoa(steps-reached) + " of " + strconv.Itoa(steps) + " calls at once. " +
			strconv.Itoa(reached) + " reached the tool and " + strconv.Itoa(failed) + " of those failed, costing " +
			strconv.Itoa(waited) + " in timeouts")
	}
}
