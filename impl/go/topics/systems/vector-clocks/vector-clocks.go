// Vector clocks: every process keeps one counter per process. It ticks its own entry at each of its
// events, stamps the whole vector on every message, and on receiving a message takes the larger of
// each pair of entries before ticking. Comparing two events' vectors entry by entry then tells
// exactly whether one happened before the other or the two are concurrent.
package vectorclocks

import (
	"strconv"

	"algoviz"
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

// stamp runs the events in order and returns the table of each event's vector. Messages are
// numbered from 0 in the order they were sent. Time runs to the right on the timeline; each process
// is a line, the first at the top.
func stamp(processes []string, events []event, timeline *algoviz.Plane, t *algoviz.Tracer) *algoviz.Grid {
	p := len(processes)
	n := len(events)
	messageNames := []string{}
	for _, e := range events {
		if e.kind == "send" {
			messageNames = append(messageNames, "m"+strconv.Itoa(len(messageNames)+1)+" "+processes[e.process]+" to "+
				processes[e.other])
		}
	}
	eventNames := []string{}
	for k := 0; k < n; k++ {
		eventNames = append(eventNames, name(k)+" at "+processes[events[k].process])
	}
	clocks := t.Table("clocks", processes, processes) // row q is process q's vector
	messages := t.Table("messages", messageNames, processes)
	vectors := t.Table("vectors", eventNames, processes)
	for q := 0; q < p; q++ {
		for r := 0; r < p; r++ {
			clocks.Set(q, r, 0)
		}
		timeline.AddPoint(0, float64(p-q), processes[q], "diamond")
		timeline.Extend(processes[q], 0, float64(p-q))
	}

	var sentBy []int // the event that sent each message
	for k := 0; k < n; k++ {
		kind := events[k].kind
		q := events[k].process
		if kind == "receive" {
			m := events[k].other
			for r := 0; r < p; r++ {
				stamp := messages.Get(m, r)
				mine := clocks.Get(q, r)
				if stamp > mine {
					clocks.Set(q, r, stamp) // learn what the sender knew
				}
			}
			for r := 0; r < p; r++ {
				messages.Mark(m, r, "done")
			}
		}
		own := clocks.Get(q, q)
		clocks.Set(q, q, own+1) // every event ticks the process's own entry
		for r := 0; r < p; r++ {
			vectors.Set(k, r, clocks.Value(q, r))
		}
		timeline.Extend(processes[q], float64(k+1), float64(p-q))
		timeline.AddPoint(float64(k+1), float64(p-q), name(k), "dot")
		switch kind {
		case "send":
			m := len(sentBy)
			sentBy = append(sentBy, k)
			for r := 0; r < p; r++ {
				messages.Set(m, r, clocks.Value(q, r)) // the message carries the whole vector
			}
			for r := 0; r < p; r++ {
				messages.Mark(m, r, "frontier")
			}
		case "receive":
			m := events[k].other
			sender := events[sentBy[m]].process
			timeline.Path("m"+strconv.Itoa(m+1),
				[][2]float64{{float64(sentBy[m] + 1), float64(p - sender)}, {float64(k + 1), float64(p - q)}}, false, "path")
		}
	}
	for q := 0; q < p; q++ {
		timeline.Extend(processes[q], float64(n+1), float64(p-q))
	}
	return vectors
}

// compare compares the vectors of events a and b entry by entry. It returns -1 if a happened
// before b, 1 if b happened before a, and 0 if they are concurrent (or the same event).
func compare(vectors *algoviz.Grid, timeline *algoviz.Plane, p, a, b int, t *algoviz.Tracer) int {
	timeline.MarkAll([]int{p + a, p + b}, "active")
	smaller := 0 // entries where a's vector is smaller
	larger := 0  // entries where a's vector is larger
	for r := 0; r < p; r++ {
		va := vectors.Get(a, r)
		vb := vectors.Get(b, r)
		vectors.Mark(b, r, "active")
		if va < vb {
			smaller++
			vectors.Mark(a, r, "target")
		} else if va > vb {
			larger++
			vectors.Mark(a, r, "rejected")
		} else {
			vectors.Mark(a, r, "pivot")
		}
	}
	var result int
	if smaller > 0 && larger == 0 {
		t.Note("No entry of " + name(a) + " is larger and at least one is smaller: " +
			name(a) + " happened before " + name(b))
		result = -1
	} else if larger > 0 && smaller == 0 {
		t.Note("No entry of " + name(a) + " is smaller and at least one is larger: " +
			name(b) + " happened before " + name(a))
		result = 1
	} else {
		t.Note(name(a) + " is smaller in one entry and larger in another: " + name(a) + " and " + name(b) +
			" are concurrent")
		result = 0
	}
	for r := 0; r < p; r++ {
		vectors.Mark(a, r, "idle")
		vectors.Mark(b, r, "idle")
	}
	timeline.MarkAll([]int{p + a, p + b}, "idle")
	return result
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "In flight")
	t.Legend("done", "Delivered")
	t.Legend("path", "Message")
	t.Legend("active", "Compared")
	t.Legend("target", "Smaller")
	t.Legend("rejected", "Larger")
	t.Legend("pivot", "Equal")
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
	vectors := stamp(processes, events, timeline, t)
	for _, query := range input.Get("queries").Items() {
		compare(vectors, timeline, p, query.At(0).Int(), query.At(1).Int(), t)
	}
}
