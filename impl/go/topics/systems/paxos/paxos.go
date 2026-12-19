// Paxos, single decree: proposers get a majority of acceptors to agree on one value, even when
// proposals compete and messages are slow. In phase 1 a proposer picks a proposal number and asks the
// acceptors to promise to ignore anything numbered lower; each promise reports the proposal the acceptor
// last accepted. With promises from a majority, in phase 2 the proposer asks them to accept its number
// with a value: the value of the highest-numbered proposal reported, or its own if none was. A value
// accepted by a majority is chosen, and every later proposal carries it.
package paxos

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	idle = iota // what a proposer is doing
	preparing
	accepting
	backingOff
	learned
)

const (
	prepareMsg = iota // kinds of message
	promiseMsg
	acceptMsg
	acceptedMsg
	rejectMsg
)

const (
	numberCol   = 0 // the columns of the proposers table
	promisesCol = 1
	acceptsCol  = 2
	valueCol    = 3
)

const (
	promisedCol       = 0 // the columns of the acceptors table
	acceptedNumberCol = 1
	acceptedValueCol  = 2
)

// message is about proposal number. value is the value to accept, or in a promise the value
// already accepted; other is, in a promise, the number already accepted, in a rejection the number
// promised.
type message struct {
	kind, proposer, acceptor, number, value, other, arrives int
}

func (m message) text() string {
	switch m.kind {
	case prepareMsg:
		return "prepare " + strconv.Itoa(m.number)
	case promiseMsg:
		if m.other > 0 {
			return "promise " + strconv.Itoa(m.number) + " [" + strconv.Itoa(m.other) + ": " + strconv.Itoa(m.value) + "]"
		}
		return "promise " + strconv.Itoa(m.number)
	case acceptMsg:
		return "accept " + strconv.Itoa(m.number) + ": " + strconv.Itoa(m.value)
	case acceptedMsg:
		return "accepted " + strconv.Itoa(m.number)
	default:
		return "reject " + strconv.Itoa(m.number) + " < " + strconv.Itoa(m.other)
	}
}

type cluster struct {
	g           *algoviz.Graph
	t           *algoviz.Tracer
	proposers   int // nodes 0 .. proposers - 1 propose; the rest accept
	acceptors   int
	majority    int
	own         []int   // the value each proposer would like chosen
	delays      [][]int // delays[p][a]: ticks a message takes between proposer p and acceptor a
	retry       []int   // ticks a rejected proposer waits before it tries a higher number
	down        []int   // acceptors that have crashed: messages to them are lost
	now         int
	phase       []int
	number      []int
	highestSeen []int // the highest number it has heard of
	best        []int // the highest accepted number reported in promises this round
	retryAt     []int
	inFlight    []message // in the order they were sent
	chosen      int       // the chosen value once a proposer has learned it; values are positive
	ptable      *algoviz.Grid
	atable      *algoviz.Grid
}

func newCluster(g *algoviz.Graph, t *algoviz.Tracer, values []int, delays [][]int, retry, down []int) *cluster {
	proposers := len(values)
	c := &cluster{g: g, t: t, proposers: proposers, acceptors: g.Size() - proposers, own: values, delays: delays,
		retry: retry, down: down, phase: make([]int, proposers), number: make([]int, proposers),
		highestSeen: make([]int, proposers), best: make([]int, proposers), retryAt: make([]int, proposers)}
	c.majority = c.acceptors/2 + 1
	for p := range c.retryAt {
		c.retryAt[p] = -1
	}
	var proposerLabels []string
	for p := 0; p < proposers; p++ {
		proposerLabels = append(proposerLabels, g.Label(p))
	}
	var acceptorLabels []string
	for a := 0; a < c.acceptors; a++ {
		acceptorLabels = append(acceptorLabels, g.Label(proposers+a))
	}
	c.ptable = t.Table("proposers", proposerLabels, []string{"number", "promises", "accepts", "value"})
	// What each acceptor has promised and accepted; an empty cell reads as 0, nothing yet.
	c.atable = t.Table("acceptors", acceptorLabels, []string{"promised", "accepted", "value"})
	for _, a := range down {
		g.MarkNode(proposers+a, "pivot")
	}
	return c
}

func (c *cluster) send(kind, p, a, n, value, other int) {
	m := message{kind, p, a, n, value, other, c.now + c.delays[p][a]}
	c.inFlight = append(c.inFlight, m)
	c.g.LabelEdge(p, c.proposers+a, m.text())
}

// showLink labels the link between p and a with the oldest message still on it, if any.
func (c *cluster) showLink(p, a int) {
	for _, m := range c.inFlight {
		if m.proposer == p && m.acceptor == a {
			c.g.LabelEdge(p, c.proposers+a, m.text())
			return
		}
	}
	c.g.ClearEdgeLabel(p, c.proposers+a)
}

// prepare is phase 1: take a number higher than any seen, and ask every acceptor for a promise.
func (c *cluster) prepare(p int) {
	n := p + 1
	for n <= c.highestSeen[p] {
		n += c.proposers // proposer p owns the numbers p + 1, p + 1 + proposers, ...
	}
	c.number[p] = n
	c.highestSeen[p] = n
	c.phase[p] = preparing
	c.best[p] = 0
	c.ptable.Set(p, numberCol, n)
	c.ptable.Set(p, promisesCol, 0)
	c.ptable.Clear(p, acceptsCol)
	c.ptable.Clear(p, valueCol)
	c.g.MarkNode(p, "frontier")
	c.t.Note(c.g.Label(p) + " starts proposal " + strconv.Itoa(n) +
		": it asks the acceptors to promise to ignore any proposal numbered below " + strconv.Itoa(n))
	for a := 0; a < c.acceptors; a++ {
		c.send(prepareMsg, p, a, n, 0, 0)
	}
}

func (c *cluster) onPrepare(m message) {
	a := m.acceptor
	promised := c.atable.Get(a, promisedCol)
	if m.number > promised {
		c.atable.Set(a, promisedCol, m.number)
		accepted := c.atable.Get(a, acceptedNumberCol)
		value := c.atable.Get(a, acceptedValueCol)
		if accepted == 0 {
			c.g.MarkNode(c.proposers+a, "visited")
		}
		c.send(promiseMsg, m.proposer, a, m.number, value, accepted)
	} else {
		c.send(rejectMsg, m.proposer, a, m.number, 0, promised)
	}
}

func (c *cluster) onPromise(m message) {
	p := m.proposer
	if c.phase[p] != preparing || m.number != c.number[p] {
		return // a late reply to a round it has left
	}
	promises := c.ptable.Get(p, promisesCol) + 1
	c.ptable.Set(p, promisesCol, promises)
	if m.other > c.best[p] { // the acceptor had accepted something: remember the highest such
		c.best[p] = m.other
		c.ptable.Set(p, valueCol, m.value)
	}
	if promises < c.majority {
		return
	}
	// Phase 2: propose the value of the highest-numbered proposal reported, or our own.
	name := c.g.Label(p)
	if c.best[p] == 0 {
		c.ptable.Set(p, valueCol, c.own[p])
		c.t.Note(name + " has promises from a majority, and none of them has accepted anything: it may propose" +
			" its own value, " + strconv.Itoa(c.own[p]))
	} else {
		reported := strconv.Itoa(c.ptable.Value(p, valueCol))
		c.t.Note(name + " has promises from a majority. The highest proposal they report as accepted is " +
			strconv.Itoa(c.best[p]) + " with value " + reported + ", so " + name + " must propose " + reported +
			", not a value of its own")
	}
	proposed := c.ptable.Get(p, valueCol)
	c.phase[p] = accepting
	c.ptable.Set(p, acceptsCol, 0)
	c.g.MarkNode(p, "active")
	for a := 0; a < c.acceptors; a++ {
		c.send(acceptMsg, p, a, c.number[p], proposed, 0)
	}
}

func (c *cluster) onAccept(m message) {
	a := m.acceptor
	promised := c.atable.Get(a, promisedCol)
	if m.number >= promised {
		c.atable.Set(a, promisedCol, m.number)
		c.atable.Set(a, acceptedNumberCol, m.number)
		c.atable.Set(a, acceptedValueCol, m.value)
		c.g.MarkNode(c.proposers+a, "path")
		c.send(acceptedMsg, m.proposer, a, m.number, m.value, 0)
	} else {
		c.send(rejectMsg, m.proposer, a, m.number, 0, promised)
	}
}

func (c *cluster) onAccepted(m message) {
	p := m.proposer
	if c.phase[p] != accepting || m.number != c.number[p] {
		return
	}
	accepts := c.ptable.Get(p, acceptsCol) + 1
	c.ptable.Set(p, acceptsCol, accepts)
	if accepts == c.majority {
		c.phase[p] = learned
		c.g.MarkNode(p, "done")
		if c.chosen == 0 {
			c.chosen = m.value
			c.t.Set("chosen", m.value)
			c.t.Note("A majority has accepted proposal " + strconv.Itoa(m.number) + ": the value " + strconv.Itoa(m.value) +
				" is chosen, and every later proposal will carry it")
		} else {
			c.t.Note("A majority has accepted proposal " + strconv.Itoa(m.number) + " too, with the same value " +
				strconv.Itoa(m.value) + ": " + c.g.Label(p) + " learns it")
		}
	}
}

func (c *cluster) onReject(m message) {
	p := m.proposer
	c.highestSeen[p] = max(c.highestSeen[p], m.other)
	if (c.phase[p] != preparing && c.phase[p] != accepting) || m.number != c.number[p] {
		return
	}
	c.phase[p] = backingOff
	c.retryAt[p] = c.now + c.retry[p]
	c.g.MarkNode(p, "rejected")
	c.t.Note(c.g.Label(c.proposers+m.acceptor) + " has promised " + strconv.Itoa(m.other) + ", so it rejects proposal " +
		strconv.Itoa(m.number) + ": " + c.g.Label(p) + " gives up this round and tries again in " +
		strconv.Itoa(c.retry[p]) + " ticks")
}

func (c *cluster) deliver(m message) {
	c.showLink(m.proposer, m.acceptor)
	toAcceptor := m.kind == prepareMsg || m.kind == acceptMsg
	if toAcceptor && slices.Contains(c.down, m.acceptor) {
		return // lost: the acceptor has crashed
	}
	if toAcceptor {
		c.g.Inspect(m.proposer, c.proposers+m.acceptor)
	} else {
		c.g.Inspect(c.proposers+m.acceptor, m.proposer)
	}
	switch m.kind {
	case prepareMsg:
		c.onPrepare(m)
	case promiseMsg:
		c.onPromise(m)
	case acceptMsg:
		c.onAccept(m)
	case acceptedMsg:
		c.onAccepted(m)
	default:
		c.onReject(m)
	}
}

// busy tells whether there is anything to see at this tick: a proposer starting, a message arriving.
func (c *cluster) busy(starts []int) bool {
	for p := 0; p < c.proposers; p++ {
		if starts[p] == c.now || c.retryAt[p] == c.now {
			return true
		}
	}
	for _, m := range c.inFlight {
		if m.arrives == c.now {
			return true
		}
	}
	return false
}

// tick runs one unit of time: proposers that start or retry, then messages that arrive.
func (c *cluster) tick(starts []int) {
	c.now++
	if c.busy(starts) {
		c.t.Set("time", c.now)
	}
	for p := 0; p < c.proposers; p++ {
		if starts[p] == c.now || (c.retryAt[p] == c.now && c.phase[p] == backingOff) {
			c.prepare(p)
		}
	}
	var arriving, later []message
	for _, m := range c.inFlight {
		if m.arrives == c.now {
			arriving = append(arriving, m)
		} else {
			later = append(later, m)
		}
	}
	c.inFlight = later
	for _, m := range arriving {
		c.deliver(m)
	}
}

// paxos runs for the given number of ticks and returns the state. Proposer p starts at tick
// starts[p] (never if -1) and would like values[p] chosen.
func paxos(g *algoviz.Graph, t *algoviz.Tracer, values, starts []int, delays [][]int, retry, down []int, ticks int) *cluster {
	c := newCluster(g, t, values, delays, retry, down)
	for k := 0; k < ticks; k++ {
		c.tick(starts)
	}
	return c
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Preparing")
	t.Legend("active", "Accepting")
	t.Legend("done", "Learned")
	t.Legend("rejected", "Backing off")
	t.Legend("visited", "Promised")
	t.Legend("path", "Accepted")
	t.Legend("pivot", "Down")
	g := t.Graph("cluster", input.Get("graph"))
	var delays [][]int
	for _, row := range input.Get("delays").Items() {
		delays = append(delays, row.Ints())
	}
	paxos(g, t, input.Get("values").Ints(), input.Get("starts").Ints(), delays,
		input.Get("retry").Ints(), input.Get("down").Ints(), input.Get("ticks").Int())
}
