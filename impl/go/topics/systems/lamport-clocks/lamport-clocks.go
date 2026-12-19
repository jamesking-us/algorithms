// Lamport clocks: every process keeps a counter. It ticks the counter at each of its events, stamps
// the counter on every message it sends, and on receiving a message sets the counter past both its
// own value and the stamp. If one event happened before another, its clock is smaller; the converse
// does not hold, and the queries at the end show why.
package lamportclocks

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	clockCol = 0 // the column of the clocks table
	stampCol = 0 // the column of the messages table
)

// event is "local" at a process, "send" from a process to other, or "receive" of message other.
type event struct {
	kind    string
	process int
	other   int
}

// name names events a, b, c, ... in the order they happen.
func name(k int) string {
	return string(rune('a' + k))
}

// lamport runs the events in order and returns the clock value of each. Messages are numbered from
// 0 in the order they were sent. Time runs to the right on the timeline; each process is a line,
// the first at the top. Point q is the name of process q, and point p + k is event k.
func lamport(processes []string, events []event, timeline *algoviz.Plane, t *algoviz.Tracer) []int {
	p := len(processes)
	n := len(events)
	messageNames := []string{}
	for _, e := range events {
		if e.kind == "send" {
			messageNames = append(messageNames, "m"+strconv.Itoa(len(messageNames)+1)+" "+processes[e.process]+" to "+
				processes[e.other])
		}
	}
	clocks := t.Table("clocks", processes, []string{"clock"})
	messages := t.Table("messages", messageNames, []string{"stamp"})
	for q := 0; q < p; q++ {
		clocks.Set(q, clockCol, 0)
		timeline.AddPoint(0, float64(p-q), processes[q], "diamond")
		timeline.Extend(processes[q], 0, float64(p-q))
	}

	clockOf := make([]int, n)
	var sentBy []int // the event that sent each message
	for k := 0; k < n; k++ {
		kind := events[k].kind
		q := events[k].process
		var clock int
		if kind == "receive" {
			m := events[k].other
			stamp := messages.Get(m, stampCol)
			local := clocks.Get(q, clockCol)
			clock = max(local, stamp) + 1 // jump past everything the sender had seen
		} else {
			clock = clocks.Get(q, clockCol) + 1 // a local event or a send: just tick
		}
		clocks.Set(q, clockCol, clock)
		clockOf[k] = clock
		timeline.Extend(processes[q], float64(k+1), float64(p-q))
		timeline.AddPoint(float64(k+1), float64(p-q), name(k)+":"+strconv.Itoa(clock), "dot")
		switch kind {
		case "send":
			m := len(sentBy)
			sentBy = append(sentBy, k)
			messages.Set(m, stampCol, clock) // the message carries the sender's clock
			messages.Mark(m, stampCol, "frontier")
		case "receive":
			m := events[k].other
			sender := events[sentBy[m]].process
			timeline.Path("m"+strconv.Itoa(m+1),
				[][2]float64{{float64(sentBy[m] + 1), float64(p - sender)}, {float64(k + 1), float64(p - q)}}, false, "path")
			messages.Mark(m, stampCol, "done")
		}
	}
	for q := 0; q < p; q++ {
		timeline.Extend(processes[q], float64(n+1), float64(p-q))
	}
	return clockOf
}

// happenedBefore returns the events that happened before event k, in order: those reached by
// walking back along each process's line and from every receive to its send.
func happenedBefore(p int, events []event, k int) []int {
	n := len(events)
	var sentBy []int
	previous := make([]int, n) // the event before on the same process
	last := make([]int, p)
	for q := range last {
		last[q] = -1
	}
	for e := 0; e < n; e++ {
		if events[e].kind == "send" {
			sentBy = append(sentBy, e)
		}
		previous[e] = last[events[e].process]
		last[events[e].process] = e
	}
	seen := make([]bool, n)
	stack := []int{k}
	for len(stack) > 0 {
		e := stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		before := []int{previous[e]}
		if events[e].kind == "receive" {
			before = append(before, sentBy[events[e].other])
		}
		for _, b := range before {
			if b >= 0 && !seen[b] {
				seen[b] = true
				stack = append(stack, b)
			}
		}
	}
	var past []int
	for e := 0; e < n; e++ {
		if seen[e] {
			past = append(past, e)
		}
	}
	return past
}

func points(p int, events []int) []int {
	var out []int
	for _, e := range events {
		out = append(out, p+e)
	}
	return out
}

// compare shows everything that happened before event b, then says whether event a (earlier in
// the run) is among it. It returns whether a happened before b.
func compare(timeline *algoviz.Plane, p int, events []event, clockOf []int, a, b int, t *algoviz.Tracer) bool {
	past := happenedBefore(p, events, b)
	if len(past) > 0 {
		timeline.MarkAll(points(p, past), "visited")
	}
	timeline.Mark(p+b, "target")
	timeline.Mark(p+a, "pivot")
	before := slices.Contains(past, a)
	ca := strconv.Itoa(clockOf[a])
	cb := strconv.Itoa(clockOf[b])
	if before {
		t.Note(name(a) + " happened before " + name(b) + ", so its clock is smaller: " + ca + " < " + cb)
	} else if clockOf[a] < clockOf[b] {
		t.Note(name(a) + " and " + name(b) + " are concurrent: no chain of messages joins them, yet " + ca + " < " + cb +
			". A smaller clock does not mean happened before")
	} else {
		t.Note(name(a) + " and " + name(b) + " are concurrent, and " + ca + " >= " + cb + " alone proves that " +
			name(a) + " did not happen before " + name(b))
	}
	shown := append(slices.Clone(past), b)
	if !before {
		shown = append(shown, a)
	}
	slices.Sort(shown)
	timeline.MarkAll(points(p, shown), "idle")
	return before
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "In flight")
	t.Legend("done", "Delivered")
	t.Legend("path", "Message")
	t.Legend("visited", "Happened before")
	t.Legend("pivot", "First event")
	t.Legend("target", "Second event")
	processes := input.Get("processes").Strs()
	var events []event
	for _, e := range input.Get("events").Items() {
		other := -1
		if e.Len() > 2 {
			other = e.At(2).Int()
		}
		events = append(events, event{e.At(0).Str(), e.At(1).Int(), other})
	}
	p := len(processes)
	timeline := t.Plane("timeline", algoviz.MustParseJSON(`{"x_min": 0, "x_max": `+strconv.Itoa(len(events)+1)+
		`, "y_min": 0, "y_max": `+strconv.Itoa(p+1)+`, "x_label": "time"}`))
	clockOf := lamport(processes, events, timeline, t)
	for _, query := range input.Get("queries").Items() {
		compare(timeline, p, events, clockOf, query.At(0).Int(), query.At(1).Int(), t)
	}
}
