// A readers-writers lock: any number of readers may hold it together, but a writer holds it
// alone. With reader preference a reader is let in whenever no writer is writing, so a stream of
// overlapping readers can keep a writer out for ever. With writer preference no new reader is let in
// while a writer is waiting, so a stream of writers can starve the readers instead. The threads
// follow a script: each arrives at a given tick and holds the lock for a given number of ticks.
package readerswriters

import (
	"strconv"

	"algoviz"
)

const (
	reading        = 0 // rows of the lock table
	writing        = 1
	readersWaiting = 2
	writersWaiting = 3
)

type state int

const (
	arriving state = iota
	waiting
	holding
	finished
)

type readersWriters struct {
	policy   string
	names    []string
	writes   []bool
	arrive   []int
	hold     []int
	t        *algoviz.Tracer
	lock     *algoviz.Grid
	timeline *algoviz.Grid
	ticks    int
	state    []state
	until    []int  // the tick at which a holder lets go
	readers  []int  // waiting readers, first come first
	writers  []int  // waiting writers, first come first
	counts   [4]int // what the lock table shows
}

func newReadersWriters(policy string, threads algoviz.JSON, ticks int, t *algoviz.Tracer) *readersWriters {
	rw := &readersWriters{policy: policy, t: t, ticks: ticks}
	for _, thread := range threads.Items() {
		rw.names = append(rw.names, thread.At(0).Str())
		rw.writes = append(rw.writes, thread.At(1).Str() == "write")
		rw.arrive = append(rw.arrive, thread.At(2).Int())
		rw.hold = append(rw.hold, thread.At(3).Int())
	}
	rw.lock = t.Table("lock", []string{"reading", "writing", "readers waiting", "writers waiting"}, []string{"count"})
	labels := []string{}
	for tick := 0; tick < ticks; tick++ {
		labels = append(labels, strconv.Itoa(tick))
	}
	rw.timeline = t.Table("timeline", rw.names, labels)
	rw.state = make([]state, len(rw.names))
	rw.until = make([]int, len(rw.names))
	for row := 0; row < 4; row++ {
		rw.lock.Set(row, 0, 0)
	}
	return rw
}

// count shows a new value in the lock table if it changed.
func (rw *readersWriters) count(row, value int) {
	if rw.counts[row] != value {
		rw.counts[row] = value
		rw.lock.Set(row, 0, value)
	}
}

func (rw *readersWriters) grant(i, now int) {
	rw.state[i] = holding
	rw.until[i] = now + rw.hold[i]
	if rw.writes[i] {
		rw.count(writing, 1)
	} else {
		rw.count(reading, rw.counts[reading]+1)
	}
}

func pollFirst(queue *[]int) int {
	first := (*queue)[0]
	*queue = (*queue)[1:]
	return first
}

// admit lets in whoever the policy allows.
func (rw *readersWriters) admit(now int) {
	if rw.policy == "writers" && len(rw.writers) > 0 {
		// A waiting writer goes next, and no new reader may pass it.
		if rw.lock.Get(writing, 0) == 0 && rw.lock.Get(reading, 0) == 0 {
			rw.grant(pollFirst(&rw.writers), now)
		}
		return
	}
	if len(rw.readers) > 0 && rw.lock.Get(writing, 0) == 0 {
		for len(rw.readers) > 0 { // readers share: all of them go in together
			rw.grant(pollFirst(&rw.readers), now)
		}
	}
	if len(rw.writers) > 0 && rw.lock.Get(writing, 0) == 0 && rw.lock.Get(reading, 0) == 0 {
		rw.grant(pollFirst(&rw.writers), now)
	}
}

// simulate runs the script. It returns, for each thread, the tick it got the lock, or -1 if it
// never did.
func (rw *readersWriters) simulate() []int {
	n := len(rw.names)
	got := make([]int, n)
	for i := range got {
		got[i] = -1
	}
	for now := 0; now < rw.ticks; now++ {
		allFinished := true
		for _, s := range rw.state {
			if s != finished {
				allFinished = false
			}
		}
		if allFinished {
			break
		}
		rw.t.Set("tick", now)
		for i := 0; i < n; i++ { // holders whose time is up let go
			if rw.state[i] == holding && rw.until[i] == now {
				rw.state[i] = finished
				if rw.writes[i] {
					rw.count(writing, 0)
				} else {
					rw.count(reading, rw.counts[reading]-1)
				}
			}
		}
		for i := 0; i < n; i++ { // new arrivals queue up
			if rw.state[i] == arriving && rw.arrive[i] == now {
				rw.state[i] = waiting
				if rw.writes[i] {
					rw.writers = append(rw.writers, i)
				} else {
					rw.readers = append(rw.readers, i)
				}
			}
		}
		rw.count(readersWaiting, len(rw.readers))
		rw.count(writersWaiting, len(rw.writers))
		rw.admit(now)
		rw.count(readersWaiting, len(rw.readers))
		rw.count(writersWaiting, len(rw.writers))
		for i := 0; i < n; i++ { // this tick's column of the timeline
			switch rw.state[i] {
			case holding:
				if got[i] < 0 {
					got[i] = now
				}
				if rw.writes[i] {
					rw.timeline.Mark(i, now, "target")
				} else {
					rw.timeline.Mark(i, now, "done")
				}
			case waiting:
				rw.timeline.Mark(i, now, "frontier")
			}
		}
	}
	for i := 0; i < n; i++ {
		if got[i] < 0 && rw.state[i] == waiting {
			rw.t.Note(rw.names[i] + " has waited since tick " + strconv.Itoa(rw.arrive[i]) +
				" and never got the lock: it is starved")
		}
	}
	return got
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Reading")
	t.Legend("target", "Writing")
	t.Legend("frontier", "Waiting")
	newReadersWriters(input.Get("policy").Str(), input.Get("threads"), input.Get("ticks").Int(), t).simulate()
}
