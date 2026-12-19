// Spinlocks and read-copy-update, with threads interleaved one shared-memory step at a time by a
// scripted schedule.
//
//   - Test-and-set: a thread atomically sets a flag and looks at the old value; 0 means it got the lock.
//     Whoever happens to try first after a release wins, so a thread can starve.
//   - Ticket lock: a thread takes the next number and waits until "now serving" reaches it: first come,
//     first served.
//   - MCS lock: a thread appends its own node to a queue with one atomic swap of the tail and spins on a
//     flag in its own node; the holder hands the lock on by clearing its successor's flag.
//   - Read-copy-update: readers take no lock at all. A writer copies the data, changes the copy, publishes
//     it with one pointer store, and frees the old version only after every reader that might still be
//     using it has finished (the grace period).
package spinlocksandrcu

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	doingCol    = 0 // columns of the threads table
	acquiredCol = 1
	spinsCol    = 2
	extraCol    = 3
)

const maxSteps = 600 // the scheduler stops here whatever happens

type thread struct {
	phase       string
	done        int // acquisitions (or reads, or updates) finished
	spins       int
	left        int // steps left in the critical section, or in the read
	ticket      int
	node        *algoviz.Node // its MCS queue node, or the version a reader holds
	predecessor *algoviz.Node
	shown       string
}

// stepper is what each mechanism does: thread i takes its next step.
type stepper interface {
	step(i int)
}

// machine is what every mechanism shares: the threads, their table, and the scheduler.
type machine struct {
	t        *algoviz.Tracer
	rounds   int
	critical int
	names    []string
	threads  []*thread
	table    *algoviz.Grid
	chart    *algoviz.Plot
	now      int // steps taken
}

func newMachine(input algoviz.JSON, names, columns []string, t *algoviz.Tracer) machine {
	m := machine{t: t, rounds: input.Get("rounds").Int(), critical: input.Get("critical").Int(), names: names}
	for range names {
		m.threads = append(m.threads, &thread{phase: "start"})
	}
	m.table = t.Table("threads", names, columns)
	for i := range names {
		m.table.Set(i, acquiredCol, 0)
		m.table.Set(i, spinsCol, 0)
	}
	return m
}

// show says what thread i is doing, if that has changed.
func (m *machine) show(i int, text, state string) {
	th := m.threads[i]
	if th.shown != text {
		th.shown = text
		m.table.SetText(i, doingCol, text)
		m.table.Mark(i, doingCol, state)
	}
}

func (m *machine) spin(i int) {
	th := m.threads[i]
	th.spins++
	m.table.Set(i, spinsCol, th.spins)
}

// enter puts thread i in its critical section.
func (m *machine) enter(i int) {
	th := m.threads[i]
	th.phase = "critical"
	th.left = m.critical
	m.show(i, "holding", "path")
}

func (m *machine) finishRound(i int) {
	th := m.threads[i]
	th.done++
	m.table.Set(i, acquiredCol, th.done)
	if m.chart != nil {
		m.chart.Add(m.names[i], float64(m.now), float64(th.done))
	}
	if th.done == m.rounds {
		th.phase = "finished"
		m.show(i, "done", "done")
	} else {
		th.phase = "start"
		m.show(i, "outside", "idle")
	}
}

func (m *machine) finished() bool {
	for _, th := range m.threads {
		if th.phase != "finished" {
			return false
		}
	}
	return true
}

// simulate runs the scripted steps, then lets the threads take turns until all are finished.
func (m *machine) simulate(schedule string, s stepper) {
	turn := 0
	for m.now < maxSteps && !m.finished() {
		var i int
		if m.now < len(schedule) {
			i = int(schedule[m.now] - '0')
		} else {
			i = turn % len(m.threads)
			turn++
		}
		m.now++
		if i < len(m.threads) && m.threads[i].phase != "finished" {
			s.step(i)
		}
	}
}

// conclude adds the last point of each thread's line in the chart, and the closing note.
func (m *machine) conclude() {
	if m.chart != nil {
		for i := range m.names {
			m.chart.Add(m.names[i], float64(m.now), float64(m.threads[i].done))
		}
	}
	var spins []string
	for i := range m.threads {
		spins = append(spins, m.names[i]+" "+strconv.Itoa(m.threads[i].spins))
	}
	m.t.Note("Finished after " + strconv.Itoa(m.now) + " steps. Steps spent spinning: " + strings.Join(spins, ", "))
}

func threadNames(count int) []string {
	var names []string
	for i := 0; i < count; i++ {
		names = append(names, "T"+strconv.Itoa(i))
	}
	return names
}

// lock is a spinlock of one of three kinds, each thread taking it `rounds` times.
type lock struct {
	machine
	kind       string
	queue      *algoviz.Nodes
	flag       int // test-and-set: 1 while the lock is held
	nextTicket int
	serving    int
	tail       *algoviz.Node // MCS: the last node in the queue
}

func newLock(input algoviz.JSON, t *algoviz.Tracer) *lock {
	columns := []string{"doing", "acquired", "spins"}
	if input.Get("mechanism").Str() == "ticket" {
		columns = []string{"doing", "acquired", "spins", "ticket"}
	}
	l := &lock{machine: newMachine(input, threadNames(input.Get("threads").Int()), columns, t)}
	l.kind = input.Get("mechanism").Str()
	l.chart = t.Plot("times acquired", l.names, "step", "acquisitions", algoviz.Steps(l.names...))
	for _, name := range l.names {
		l.chart.Add(name, 0, 0)
	}
	switch l.kind {
	case "tas":
		t.Set("lock", 0)
	case "ticket":
		t.Set("next ticket", 0)
		t.Set("now serving", 0)
	default:
		l.queue = t.Nodes("queue", "list")
	}
	return l
}

func (l *lock) step(i int) {
	th := l.threads[i]
	switch {
	case th.phase == "critical":
		th.left--
		if th.left == 0 {
			th.phase = "release"
		}
	case th.phase == "release" || th.phase == "handing over":
		l.release(i)
	case l.kind == "tas":
		l.testAndSet(i)
	case l.kind == "ticket":
		l.takeTicket(i)
	default:
		l.mcs(i)
	}
}

// testAndSet is one atomic test-and-set: write 1 into the flag and look at what was there.
func (l *lock) testAndSet(i int) {
	old := l.flag
	l.flag = 1
	if old == 0 {
		l.t.Set("lock", 1)
		l.enter(i)
	} else {
		l.spin(i)
		l.show(i, "waiting", "frontier")
	}
}

func (l *lock) takeTicket(i int) {
	th := l.threads[i]
	switch {
	case th.phase == "start": // one atomic fetch-and-add
		th.ticket = l.nextTicket
		l.nextTicket++
		l.t.Set("next ticket", l.nextTicket)
		l.table.Set(i, extraCol, th.ticket)
		th.phase = "waiting"
		l.show(i, "waiting", "frontier")
	case l.serving == th.ticket:
		l.enter(i)
	default:
		l.spin(i)
	}
}

func (l *lock) mcs(i int) {
	th := l.threads[i]
	switch {
	case th.phase == "start": // one atomic swap: the tail becomes this thread's node
		th.node = l.queue.Create(1, l.names[i])
		th.predecessor = l.tail
		l.tail = th.node
		l.queue.Pointer("tail", l.tail)
		if th.predecessor == nil {
			th.node.SetValue(0)
			th.node.Mark("path")
			l.enter(i)
		} else {
			th.phase = "linking"
			l.show(i, "linking", "frontier")
		}
	case th.phase == "linking":
		th.predecessor.SetNext(th.node)
		th.phase = "waiting"
		l.show(i, "waiting", "frontier")
	case th.node.Value() == 0: // a read of its own node only
		th.node.Mark("path")
		l.enter(i)
	default:
		l.spin(i)
	}
}

func (l *lock) release(i int) {
	th := l.threads[i]
	switch l.kind {
	case "tas":
		l.flag = 0
		l.t.Set("lock", 0)
	case "ticket":
		l.serving++
		l.t.Set("now serving", l.serving)
	default:
		node := th.node
		if node.Next() == nil {
			if l.tail == node { // compare-and-swap the tail from this node to nil: nobody is waiting
				l.tail = nil
				l.queue.Drop("tail")
				l.queue.Free(node)
			} else if th.phase == "release" { // someone has swapped the tail but not linked yet
				th.phase = "handing over"
				l.show(i, "handoff", "frontier")
				l.t.Note(l.names[i] + " finds no successor linked, but the tail is no longer its node: a thread " +
					"is between its swap and its link. " + l.names[i] + " must wait for it")
				return
			} else {
				l.spin(i)
				return
			}
		} else {
			node.Next().SetValue(0) // hand the lock straight to the next thread in the queue
			l.queue.Free(node)
		}
		th.node = nil
	}
	l.finishRound(i)
}

func rcuNames(count int) []string {
	names := []string{"writer"}
	for k := 1; k < count; k++ {
		names = append(names, "reader "+strconv.Itoa(k))
	}
	return names
}

// rcu has one writer (thread 0) and some readers sharing a pointer to the current version of the data.
type rcu struct {
	machine
	grace      bool
	versions   *algoviz.Nodes
	made       int
	current    *algoviz.Node
	old        *algoviz.Node
	copy       *algoviz.Node
	freed      []int // the versions freed, by node number
	waitingFor []int // readers that may still hold the old version
	reading    []bool
	explained  bool // the grace period has been explained once
}

func newRcu(input algoviz.JSON, t *algoviz.Tracer) *rcu {
	r := &rcu{machine: newMachine(input, rcuNames(input.Get("threads").Int()),
		[]string{"doing", "finished", "spins", "sees"}, t), made: 1}
	r.grace = input.Get("grace").Bool()
	r.versions = t.Nodes("versions", "list")
	r.current = r.versions.Create(1, "v1")
	r.versions.Pointer("current", r.current)
	r.reading = make([]bool, len(r.names))
	return r
}

func label(node *algoviz.Node) string {
	return "v" + strconv.Itoa(node.ID()+1)
}

func (r *rcu) step(i int) {
	if i == 0 {
		r.write(i)
	} else {
		r.read(i)
	}
}

func (r *rcu) read(i int) {
	th := r.threads[i]
	switch th.phase {
	case "start": // enter a read-side section and load the pointer: no lock, no write
		r.reading[i] = true
		th.node = r.current
		r.versions.Pointer(r.names[i], th.node)
		r.table.SetText(i, extraCol, label(th.node))
		th.phase = "reading"
		th.left = r.critical
		r.show(i, "reading", "path")
	case "reading":
		if slices.Contains(r.freed, th.node.ID()) {
			if th.shown != "unsafe" {
				r.t.Note("The writer has freed " + label(th.node) + ", which " + r.names[i] +
					" still holds: it reads memory that may already hold something else")
			}
			r.show(i, "unsafe", "rejected")
		} else {
			th.node.Value() // a read of the version it holds
		}
		th.left--
		if th.left == 0 {
			th.phase = "leaving"
		}
	default: // leave the read-side section
		r.reading[i] = false
		if k := slices.Index(r.waitingFor, i); k >= 0 {
			r.waitingFor = slices.Delete(r.waitingFor, k, k+1)
			r.t.Set("grace period", r.waited())
		}
		r.versions.Drop(r.names[i])
		r.table.Clear(i, extraCol)
		r.finishRound(i)
	}
}

func (r *rcu) waiting(readers []int) string {
	var names []string
	for _, k := range readers {
		names = append(names, r.names[k])
	}
	return strings.Join(names, ", ")
}

func (r *rcu) waited() string {
	if len(r.waitingFor) == 0 {
		return "over"
	}
	return "waiting for " + r.waiting(r.waitingFor)
}

func (r *rcu) write(i int) {
	th := r.threads[i]
	switch th.phase {
	case "start": // copy the current version into new memory
		r.made++
		value := r.current.Value()
		r.copy = r.versions.Create(value, "v"+strconv.Itoa(r.made))
		r.show(i, "copying", "frontier")
		th.phase = "update"
	case "update": // change the private copy: no reader can see it yet
		r.copy.SetValue(r.copy.Peek() + 1)
		r.show(i, "editing", "frontier")
		th.phase = "publish"
	case "publish": // one pointer store makes the copy current
		r.old = r.current
		r.current = r.copy
		r.versions.Pointer("current", r.current)
		r.waitingFor = nil
		for k := 1; k < len(r.threads); k++ {
			if r.reading[k] {
				r.waitingFor = append(r.waitingFor, k)
			}
		}
		if r.grace {
			if len(r.waitingFor) > 0 && !r.explained {
				r.t.Note(label(r.current) + " is published: readers from now on see it. Readers already inside " +
					"may hold " + label(r.old) + ", so it must stay until each of them has left")
			}
			r.t.Set("grace period", r.waited())
			th.phase = "waiting"
			r.show(i, "waiting", "frontier")
		} else {
			th.phase = "free"
			r.show(i, "freeing", "rejected")
		}
	case "waiting":
		if len(r.waitingFor) > 0 {
			r.spin(i)
		} else {
			if !r.explained {
				r.explained = true
				r.t.Note("Every reader that could have seen " + label(r.old) + " has left: the grace period is " +
					"over and nobody can reach " + label(r.old) + " any more")
			}
			th.phase = "free"
			r.show(i, "freeing", "frontier")
		}
	default: // free the old version
		if len(r.waitingFor) > 0 {
			r.t.Note("The writer frees " + label(r.old) + " while " + r.waiting(r.waitingFor) +
				" may still be reading it")
		}
		r.freed = append(r.freed, r.old.ID())
		r.versions.Free(r.old)
		r.old = nil
		r.t.Set("grace period", nil)
		r.finishRound(i)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	if input.Get("mechanism").Str() == "rcu" {
		t.Legend("path", "Reading")
		t.Legend("frontier", "Writing")
		t.Legend("rejected", "Unsafe")
		t.Legend("done", "Finished")
		r := newRcu(input, t)
		r.simulate(input.Get("schedule").Str(), r)
		r.conclude()
	} else {
		t.Legend("path", "Holds the lock")
		t.Legend("frontier", "Waiting")
		t.Legend("done", "Finished")
		l := newLock(input, t)
		l.simulate(input.Get("schedule").Str(), l)
		l.conclude()
	}
}
