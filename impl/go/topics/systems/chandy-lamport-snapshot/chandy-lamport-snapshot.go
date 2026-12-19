// Chandy-Lamport snapshot: record a consistent global state of processes that keep passing messages
// over FIFO channels, without stopping them. The initiator records its own state and sends a marker on
// every outgoing channel. A process that receives its first marker records its state, sends markers on
// all its outgoing channels, and starts recording what arrives on its other incoming channels; each
// channel's recording stops when the marker comes down it. What a channel recorded is what was in
// flight across the cut.
package chandylamportsnapshot

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	marker      = -1 // a message is a number of tokens, or the marker
	recordedCol = 0  // the column of the snapshot table
)

type snapshot struct {
	g             *algoviz.Graph
	t             *algoviz.Tracer
	n             int
	tokens        []int
	channels      []algoviz.Edge // channel c runs from process u to process v
	queue         [][]int        // oldest message first
	stateRecorded []bool
	recording     []bool
	table         *algoviz.Grid
}

func newSnapshot(g *algoviz.Graph, t *algoviz.Tracer, tokens []int) *snapshot {
	s := &snapshot{g: g, t: t, n: g.Size(), tokens: slices.Clone(tokens), channels: g.Edges()}
	s.queue = make([][]int, len(s.channels))
	s.stateRecorded = make([]bool, s.n)
	s.recording = make([]bool, len(s.channels))
	var rows []string
	for p := 0; p < s.n; p++ {
		rows = append(rows, g.Label(p))
	}
	for _, c := range s.channels {
		rows = append(rows, g.Label(c.U)+" to "+g.Label(c.V))
	}
	s.table = t.Table("snapshot", rows, []string{"recorded"})
	total := 0
	for p := 0; p < s.n; p++ {
		g.SetValue(p, float64(s.tokens[p]))
		total += s.tokens[p]
	}
	t.Set("tokens", total)
	return s
}

func (s *snapshot) channel(u, v int) int {
	for c := range s.channels {
		if s.channels[c].U == u && s.channels[c].V == v {
			return c
		}
	}
	return -1
}

// show labels a channel with what is in it, the next message to arrive first; M is a marker.
func (s *snapshot) show(c int) {
	ch := s.channels[c]
	if len(s.queue[c]) == 0 {
		s.g.ClearEdgeLabel(ch.U, ch.V)
		return
	}
	var parts []string
	for _, m := range s.queue[c] {
		if m == marker {
			parts = append(parts, "M")
		} else {
			parts = append(parts, strconv.Itoa(m))
		}
	}
	s.g.LabelEdge(ch.U, ch.V, strings.Join(parts, " "))
}

func (s *snapshot) send(u, v, message int) {
	c := s.channel(u, v)
	s.queue[c] = append(s.queue[c], message)
	s.show(c)
}

// transfer lets process p send some of its tokens to q.
func (s *snapshot) transfer(p, q, amount int) {
	s.tokens[p] -= amount
	s.g.SetValue(p, float64(s.tokens[p]))
	s.send(p, q, amount)
}

// recordState lets process p record its own state, send a marker on every outgoing channel and
// start recording every incoming channel except via, the one its first marker came down (-1 for
// the initiator).
func (s *snapshot) recordState(p, via int) {
	s.stateRecorded[p] = true
	s.table.Set(p, recordedCol, s.tokens[p])
	s.g.MarkNode(p, "done")
	for _, c := range s.channels {
		if c.U == p {
			s.send(p, c.V, marker)
		}
	}
	for c := range s.channels {
		if s.channels[c].V == p && c != via {
			s.recording[c] = true
			s.table.Set(s.n+c, recordedCol, 0)
			s.g.MarkEdge(s.channels[c].U, s.channels[c].V, "frontier")
		}
	}
}

// receive delivers the oldest message on channel c.
func (s *snapshot) receive(c int) {
	u := s.channels[c].U
	v := s.channels[c].V
	message := s.queue[c][0]
	s.queue[c] = s.queue[c][1:]
	s.g.Inspect(u, v)
	s.show(c)
	if message == marker {
		if !s.stateRecorded[v] {
			s.t.Note(s.g.Label(v) + " gets its first marker, from " + s.g.Label(u) + ": it records its " +
				strconv.Itoa(s.tokens[v]) + " tokens, and the channel from " + s.g.Label(u) + " as empty")
			s.table.Set(s.n+c, recordedCol, 0)
			s.finishChannel(c)
			s.recordState(v, c)
		} else {
			s.recording[c] = false
			s.finishChannel(c)
		}
		return
	}
	s.tokens[v] += message
	s.g.SetValue(v, float64(s.tokens[v]))
	if s.recording[c] { // sent before u recorded its state, received after v recorded its own
		recorded := s.table.Get(s.n+c, recordedCol)
		s.table.Set(s.n+c, recordedCol, recorded+message)
		s.t.Note("This message of " + strconv.Itoa(message) + " was in flight across the cut: it goes into the record of the" +
			" channel from " + s.g.Label(u) + " to " + s.g.Label(v))
	}
}

func (s *snapshot) finishChannel(c int) {
	s.g.MarkEdge(s.channels[c].U, s.channels[c].V, "done")
	s.table.Mark(s.n+c, recordedCol, "done")
}

// drain delivers everything still in the channels, a message from each in turn, so every marker
// arrives.
func (s *snapshot) drain() {
	for slices.ContainsFunc(s.queue, func(q []int) bool { return len(q) > 0 }) {
		for c := range s.channels {
			if len(s.queue[c]) > 0 {
				s.receive(c)
			}
		}
	}
}

// chandyLamport plays the events, then drains the channels, and returns the snapshot. An event is
// ["send", p, q, k] (p sends k tokens to q), ["receive", p, q] (the oldest message from p to q
// arrives) or ["snapshot", p] (p starts a snapshot).
func chandyLamport(g *algoviz.Graph, t *algoviz.Tracer, tokens []int, events []algoviz.JSON) *snapshot {
	s := newSnapshot(g, t, tokens)
	for _, e := range events {
		kind := e.At(0).Str()
		p := e.At(1).Int()
		if kind == "send" {
			s.transfer(p, e.At(2).Int(), e.At(3).Int())
		} else if kind == "receive" {
			s.receive(s.channel(p, e.At(2).Int()))
		} else if !s.stateRecorded[p] {
			t.Note(g.Label(p) + " starts a snapshot: it records its " + strconv.Itoa(s.tokens[p]) +
				" tokens and sends a marker on each of its outgoing channels")
			s.recordState(p, -1)
		}
	}
	s.drain()
	total := 0
	for row := 0; row < s.table.Rows(); row++ {
		total += s.table.Get(row, recordedCol)
	}
	t.Set("tokens in snapshot", total)
	t.Note("The snapshot holds " + strconv.Itoa(total) + " tokens, as many as the system has always had: no token is counted" +
		" twice and none is missed")
	return s
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Recording")
	t.Legend("done", "Recorded")
	g := t.Graph("processes", input.Get("graph"))
	chandyLamport(g, t, input.Get("tokens").Ints(), input.Get("events").Items())
}
