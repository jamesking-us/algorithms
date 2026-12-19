// Bully leader election: every process has a distinct id, and the live process with the highest id
// should be coordinator. A process that finds the coordinator gone sends an election message to every
// process with a higher id. Any of them that is alive answers, which tells the sender to stand aside,
// and holds an election of its own. A process that hears no answer before its timeout has the highest
// live id: it becomes coordinator and announces it to everyone below.
package bullyelection

import (
	"strconv"

	"algoviz"
)

const (
	idle = iota
	electing
	waiting
	coordinatorState
	down
)

const (
	election = iota // kinds of message
	answer
	announce
)

var kindNames = []string{"election", "answer", "coordinator"}

type message struct {
	kind, sender, receiver, arrives int
}

// crash takes a process down at tick down and brings it back at tick up, or never if up is -1.
type crash struct {
	process, down, up int
}

// detection is a process finding the coordinator gone at tick at.
type detection struct {
	process, at int
}

type bully struct {
	g           *algoviz.Graph
	t           *algoviz.Tracer
	prng        *algoviz.Prng
	delay       int // a message takes 1 .. delay ticks
	timeout     int // how long to wait for an answer: at least a round trip, 2 * delay
	n           int // process p has id p + 1
	now         int
	state       []int
	coordinator []int // whom each process takes to be coordinator
	deadline    []int
	inFlight    []message // in the order they were sent
}

func newBully(g *algoviz.Graph, t *algoviz.Tracer, prng *algoviz.Prng, delay, timeout int) *bully {
	n := g.Size()
	b := &bully{g: g, t: t, prng: prng, delay: delay, timeout: timeout, n: n, state: make([]int, n),
		coordinator: make([]int, n), deadline: make([]int, n)}
	for p := 0; p < n; p++ {
		b.coordinator[p] = n - 1
		b.deadline[p] = -1
	}
	for p := 0; p < n; p++ {
		g.SetValue(p, float64(n)) // everyone starts out following the highest id
	}
	b.state[n-1] = coordinatorState
	g.MarkNode(n-1, "done")
	return b
}

func (b *bully) send(kind, sender, receiver int) {
	arrives := b.now + 1 + b.prng.NextInt(b.delay)
	b.inFlight = append(b.inFlight, message{kind, sender, receiver, arrives})
	b.g.LabelEdge(sender, receiver, kindNames[kind])
}

// showLink labels the link between u and v with the oldest message still on it, if any.
func (b *bully) showLink(u, v int) {
	for _, m := range b.inFlight {
		if (m.sender == u && m.receiver == v) || (m.sender == v && m.receiver == u) {
			b.g.LabelEdge(u, v, kindNames[m.kind])
			return
		}
	}
	b.g.ClearEdgeLabel(u, v)
}

// startElection challenges every process with a higher id, and waits for an answer.
func (b *bully) startElection(p int) {
	b.state[p] = electing
	b.g.MarkNode(p, "frontier")
	b.deadline[p] = b.now + b.timeout
	for q := p + 1; q < b.n; q++ {
		b.send(election, p, q)
	}
}

func (b *bully) becomeCoordinator(p int) {
	b.state[p] = coordinatorState
	b.deadline[p] = -1
	b.coordinator[p] = p
	b.g.MarkNode(p, "done")
	b.g.SetValue(p, float64(p+1))
	for q := 0; q < p; q++ {
		b.send(announce, p, q)
	}
}

func (b *bully) deliver(m message) {
	b.showLink(m.sender, m.receiver)
	r := m.receiver
	if b.state[r] == down {
		return // lost: nobody is listening
	}
	b.g.Inspect(m.sender, r)
	switch m.kind {
	case election:
		b.send(answer, r, m.sender) // "I am alive and outrank you"
		if b.state[r] == idle || b.state[r] == coordinatorState {
			b.startElection(r)
		}
	case answer:
		if b.state[r] == electing {
			b.state[r] = waiting // someone higher is alive: wait for its announcement
			b.g.MarkNode(r, "visited")
			b.deadline[r] = b.now + 2*b.timeout // the winner's own timeout and a round trip
		}
	default:
		if m.sender < r {
			if b.state[r] == idle || b.state[r] == coordinatorState {
				b.t.Note(b.g.Label(m.sender) + " claims to be coordinator, but " + b.g.Label(r) +
					" has a higher id and challenges it")
				b.startElection(r)
			}
			return
		}
		b.state[r] = idle
		b.deadline[r] = -1
		b.coordinator[r] = m.sender
		b.g.MarkNode(r, "idle")
		b.g.SetValue(r, float64(m.sender+1))
	}
}

// busy tells whether there is anything to see at this tick: a message arriving, a timer firing,
// a crash.
func (b *bully) busy(crashes []crash, detections []detection) bool {
	for _, m := range b.inFlight {
		if m.arrives == b.now {
			return true
		}
	}
	for p := 0; p < b.n; p++ {
		if b.deadline[p] == b.now {
			return true
		}
	}
	for _, c := range crashes {
		if c.down == b.now || c.up == b.now {
			return true
		}
	}
	for _, d := range detections {
		if d.at == b.now {
			return true
		}
	}
	return false
}

// tick runs one unit of time: crashes and restarts, then processes that notice the coordinator is
// gone, then messages that arrive, then timers that run out.
func (b *bully) tick(crashes []crash, detections []detection) {
	b.now++
	if b.busy(crashes, detections) {
		b.t.Set("time", b.now)
	}
	for _, c := range crashes {
		if c.down == b.now {
			b.state[c.process] = down
			b.deadline[c.process] = -1
			b.g.MarkNode(c.process, "rejected")
			b.t.Note(b.g.Label(c.process) + " crashes")
		} else if c.up == b.now {
			b.t.Note(b.g.Label(c.process) + " restarts and holds an election at once")
			b.startElection(c.process)
		}
	}
	for _, d := range detections {
		if d.at == b.now && b.state[d.process] == idle {
			b.t.Note(b.g.Label(d.process) + " gets no reply from coordinator " +
				b.g.Label(b.coordinator[d.process]) + " and starts an election")
			b.startElection(d.process)
		}
	}
	var arriving, later []message
	for _, m := range b.inFlight {
		if m.arrives == b.now {
			arriving = append(arriving, m)
		} else {
			later = append(later, m)
		}
	}
	b.inFlight = later
	for _, m := range arriving {
		b.deliver(m)
	}
	for p := 0; p < b.n; p++ {
		if b.deadline[p] != b.now {
			continue
		}
		switch b.state[p] {
		case electing:
			b.t.Note("No answer reached " + b.g.Label(p) + " within " + strconv.Itoa(b.timeout) +
				" ticks: no live process outranks it, so it is coordinator")
			b.becomeCoordinator(p)
		case waiting:
			b.t.Note(b.g.Label(p) + " was answered but never told who won: the process above it must have failed," +
				" so it starts again")
			b.startElection(p)
		}
	}
}

// elect runs the processes for the given number of ticks and returns them.
func elect(g *algoviz.Graph, t *algoviz.Tracer, seed uint64, delay, timeout, ticks int, crashes []crash,
	detections []detection) *bully {
	b := newBully(g, t, algoviz.NewPrng(seed), delay, timeout)
	for k := 0; k < ticks; k++ {
		b.tick(crashes, detections)
	}
	return b
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Electing")
	t.Legend("visited", "Outranked")
	t.Legend("done", "Coordinator")
	t.Legend("rejected", "Down")
	g := t.Graph("processes", input.Get("graph"))
	var crashes []crash
	for _, c := range input.Get("crashes").Items() {
		crashes = append(crashes, crash{c.At(0).Int(), c.At(1).Int(), c.At(2).Int()})
	}
	var detections []detection
	for _, d := range input.Get("detections").Items() {
		detections = append(detections, detection{d.At(0).Int(), d.At(1).Int()})
	}
	elect(g, t, uint64(input.Get("seed").Int()), input.Get("delay").Int(), input.Get("timeout").Int(),
		input.Get("ticks").Int(), crashes, detections)
}
