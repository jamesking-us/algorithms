// Peterson's algorithm: mutual exclusion for two threads from plain reads and writes. A thread
// raises its flag to say it wants to enter, then gives the turn to the other thread, and waits
// while the other's flag is up and the turn is still the other's. Whoever wrote `turn` last waits.
// The threads are interleaved one shared-memory step at a time by a schedule: a scripted prefix,
// then a seeded random choice.
package petersonalgorithm

import (
	"slices"
	"strconv"

	"algoviz"
)

const turnRow = 2 // rows 0 and 1 of the shared table are the flags

// step is one of the steps of each thread's loop.
type step int

const (
	raise step = iota
	giveTurn
	checkFlag
	checkTurn
	critical
	lower
)

var lineText = []string{
	"flag[me] = 1", "turn = other", "while flag[other]", "and turn == other", "critical section", "flag[me] = 0",
}

const maxSteps = 200 // the scheduler stops here even if a thread has not finished

// programOf returns Peterson's order, and two broken variants: the turn given before the flag is
// raised, and no turn at all.
func programOf(variant string) []step {
	switch variant {
	case "turn-first":
		return []step{giveTurn, raise, checkFlag, checkTurn, critical, lower}
	case "flags-only":
		return []step{raise, checkFlag, critical, lower}
	default:
		return []step{raise, giveTurn, checkFlag, checkTurn, critical, lower}
	}
}

type peterson struct {
	program []step
	rounds  int
	t       *algoviz.Tracer
	shared  *algoviz.Grid
	code    *algoviz.Grid
	chart   *algoviz.Plot
	pc      [2]int // the position in the program of each thread's next step
	done    [2]int // rounds finished
	inside  int
	most    int
}

func newPeterson(variant string, rounds int, t *algoviz.Tracer) *peterson {
	p := &peterson{program: programOf(variant), rounds: rounds, t: t}
	p.shared = t.Table("shared", []string{"flag[0]", "flag[1]", "turn"}, []string{"value"})
	var lines []string
	for _, s := range p.program {
		lines = append(lines, lineText[s])
	}
	p.code = t.Table("program", []string{"T0", "T1"}, lines)
	p.chart = t.Plot("critical section", []string{"threads inside"}, "step", "threads")
	for row := 0; row < 3; row++ {
		p.shared.Set(row, 0, 0)
	}
	for i := 0; i < 2; i++ {
		p.code.Mark(i, 0, "active")
	}
	p.chart.Add("threads inside", 0, 0)
	return p
}

func (p *peterson) at(i int) step {
	return p.program[p.pc[i]]
}

func (p *peterson) next(i int) step {
	return p.program[p.pc[i]+1]
}

// goTo moves thread i's program counter to s, and shows where it is.
func (p *peterson) goTo(i int, s step) {
	p.code.Mark(i, p.pc[i], "idle")
	p.pc[i] = slices.Index(p.program, s)
	if s == critical {
		p.code.Mark(i, p.pc[i], "path")
	} else {
		p.code.Mark(i, p.pc[i], "active")
	}
}

// stuck tells whether every unfinished thread is spinning on a flag that can no longer change.
func (p *peterson) stuck() bool {
	for i := 0; i < 2; i++ {
		if p.done[i] < p.rounds &&
			(p.at(i) != checkFlag || slices.Contains(p.program, checkTurn) || p.shared.Value(1-i, 0) == 0) {
			return false
		}
	}
	return true
}

// step lets thread i carry out its next step, which reads or writes one shared variable.
func (p *peterson) step(i, now int) {
	other := 1 - i
	switch p.at(i) {
	case raise:
		p.shared.Set(i, 0, 1)
		p.goTo(i, p.next(i))
	case giveTurn:
		p.shared.Set(turnRow, 0, other)
		p.goTo(i, p.next(i))
	case checkFlag:
		if p.shared.Get(other, 0) == 0 {
			p.enter(i, now) // the other thread does not want in
		} else if slices.Contains(p.program, checkTurn) {
			p.goTo(i, checkTurn)
		}
		// otherwise spin on the flag
	case checkTurn:
		if p.shared.Get(turnRow, 0) == other {
			p.goTo(i, checkFlag) // the other thread has the turn: keep waiting
		} else {
			p.enter(i, now)
		}
	case critical: // leave the critical section
		p.chart.Add("threads inside", float64(now), float64(p.inside))
		p.inside--
		p.chart.Add("threads inside", float64(now), float64(p.inside))
		p.goTo(i, lower)
	case lower:
		p.shared.Set(i, 0, 0)
		p.done[i]++
		if p.done[i] == p.rounds {
			p.code.Mark(i, p.pc[i], "done")
		} else {
			p.goTo(i, p.program[0])
		}
	}
}

func (p *peterson) enter(i, now int) {
	p.goTo(i, critical)
	p.chart.Add("threads inside", float64(now), float64(p.inside))
	p.inside++
	p.chart.Add("threads inside", float64(now), float64(p.inside))
	p.most = max(p.most, p.inside)
	if p.inside > 1 {
		p.t.Note("Both threads are in the critical section: mutual exclusion is broken")
	}
}

// simulate runs the threads until both have finished their rounds. It returns the most that were
// ever inside the critical section at once.
func (p *peterson) simulate(schedule string, seed uint64) int {
	prng := algoviz.NewPrng(seed)
	running := -1
	for now := 1; now <= maxSteps; now++ {
		if p.done[0] == p.rounds && p.done[1] == p.rounds {
			break
		}
		if p.stuck() {
			p.t.Note("Both flags are up and each thread waits for the other's to fall: they wait for ever")
			break
		}
		var i int
		if now <= len(schedule) {
			i = int(schedule[now-1] - '0')
		} else {
			i = prng.NextInt(2)
		}
		if p.done[i] == p.rounds {
			i = 1 - i // a finished thread has nothing left to run
		}
		if i != running {
			running = i
			p.t.Set("running", "T"+strconv.Itoa(i))
		}
		p.step(i, now)
	}
	p.t.Set("most inside at once", p.most)
	return p.most
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Next step")
	t.Legend("path", "In critical section")
	t.Legend("done", "Finished")
	p := newPeterson(input.Get("variant").Str(), input.Get("rounds").Int(), t)
	p.simulate(input.Get("schedule").Str(), uint64(input.Get("seed").Int()))
}
