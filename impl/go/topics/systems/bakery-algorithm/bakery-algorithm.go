// Lamport's bakery algorithm: mutual exclusion for n threads from plain reads and writes. A thread
// takes a number one larger than any it can see, then waits until every thread with a smaller
// (number, thread) pair is done. The `choosing` flag makes a thread wait for anyone still picking
// a number. A seeded scheduler interleaves the threads one atomic step at a time.
package bakeryalgorithm

import (
	"strconv"

	"algoviz"
)

const (
	choosing = 0 // columns of the shared table
	number   = 1
)

// at is where each thread is in its loop.
type at int

const (
	outside at = iota
	reading
	taking
	chosen
	waitChoosing
	waitNumber
	inside
	done
)

const maxSteps = 400 // the scheduler stops here even if some thread has not finished

// after returns the next thread from j on that is not thread i itself.
func after(i, j int) int {
	if j == i {
		return j + 1
	}
	return j
}

// goesFirst tells whether thread j, holding other, goes before thread i, holding mine. Lower
// numbers go first, and equal numbers are ordered by thread.
func goesFirst(other, j, mine, i int) bool {
	return other != 0 && (other < mine || (other == mine && j < i))
}

// simulate runs n threads that each enter the critical section rounds times. It returns the most
// threads that were ever inside it at once.
func simulate(n, rounds int, seed uint64, useChoosing bool, t *algoviz.Tracer) int {
	var names []string
	for i := 0; i < n; i++ {
		names = append(names, "T"+strconv.Itoa(i))
	}
	shared := t.Table("shared", names, []string{"choosing", "number"})
	chart := t.Plot("critical section", []string{"threads inside"}, "step", "threads")
	for i := 0; i < n; i++ {
		shared.Set(i, choosing, 0)
		shared.Set(i, number, 0)
	}
	prng := algoviz.NewPrng(seed)
	where := make([]at, n)
	j := make([]int, n)       // the thread each one is reading or waiting for
	largest := make([]int, n) // the largest number each has seen while choosing
	entered := make([]int, n)
	in := 0
	most := 0
	running := -1
	chart.Add("threads inside", 0, 0)
	for step := 1; step <= maxSteps; step++ {
		var ready []int
		for k := 0; k < n; k++ {
			if where[k] != done {
				ready = append(ready, k)
			}
		}
		if len(ready) == 0 {
			break
		}
		i := ready[prng.NextInt(len(ready))]
		if i != running {
			running = i
			t.Set("running", names[i])
		}

		switch where[i] {
		case outside: // the doorway: announce, then look at every number
			markRow(shared, i, "active")
			if useChoosing {
				shared.Set(i, choosing, 1)
			}
			largest[i] = 0
			j[i] = after(i, 0)
			where[i] = reading
		case reading:
			seen := shared.Get(j[i], number)
			largest[i] = max(largest[i], seen)
			j[i] = after(i, j[i]+1)
			if j[i] == n {
				where[i] = taking
			}
		case taking:
			num := largest[i] + 1
			shared.Set(i, number, num)
			for k := 0; k < n; k++ {
				if k != i && shared.Value(k, number) == num {
					t.Note(names[i] + " takes number " + strconv.Itoa(num) + ", the same as " + names[k] +
						": a tie goes to the lower thread")
				}
			}
			where[i] = chosen
		case chosen: // leave the doorway and start waiting for the others in turn
			if useChoosing {
				shared.Set(i, choosing, 0)
			}
			markRow(shared, i, "frontier")
			j[i] = after(i, 0)
			if useChoosing {
				where[i] = waitChoosing
			} else {
				where[i] = waitNumber
			}
		case waitChoosing:
			if shared.Get(j[i], choosing) == 0 { // otherwise spin: j is still choosing
				where[i] = waitNumber
			}
		case waitNumber:
			other := shared.Get(j[i], number)
			if !goesFirst(other, j[i], shared.Value(i, number), i) { // otherwise spin: j goes first
				j[i] = after(i, j[i]+1)
				if useChoosing {
					where[i] = waitChoosing
				} else {
					where[i] = waitNumber
				}
				if j[i] == n { // nobody goes first: enter
					where[i] = inside
					markRow(shared, i, "path")
					chart.Add("threads inside", float64(step), float64(in))
					in++
					chart.Add("threads inside", float64(step), float64(in))
					most = max(most, in)
					if in > 1 {
						t.Note(strconv.Itoa(in) + " threads are in the critical section at once: mutual exclusion is broken")
					}
				}
			}
		case inside: // leave the critical section
			shared.Set(i, number, 0)
			chart.Add("threads inside", float64(step), float64(in))
			in--
			chart.Add("threads inside", float64(step), float64(in))
			entered[i]++
			if entered[i] == rounds {
				where[i] = done
				markRow(shared, i, "done")
			} else {
				where[i] = outside
				markRow(shared, i, "idle")
			}
		case done:
		}
	}
	t.Set("most inside at once", most)
	return most
}

func markRow(shared *algoviz.Grid, i int, state string) {
	shared.Mark(i, choosing, state)
	shared.Mark(i, number, state)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Choosing")
	t.Legend("frontier", "Waiting")
	t.Legend("path", "In critical section")
	t.Legend("done", "Finished")
	simulate(input.Get("threads").Int(), input.Get("rounds").Int(), uint64(input.Get("seed").Int()),
		input.Get("choosing").Bool(), t)
}
