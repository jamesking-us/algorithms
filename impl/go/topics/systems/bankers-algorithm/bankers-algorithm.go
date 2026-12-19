// Banker's algorithm: grant a request for resources only if the state afterwards is safe, that
// is, if there is still an order in which every process can be given the rest of its maximum claim,
// finish, and hand back everything it holds. The safety check searches for that order.
package bankersalgorithm

import (
	"algoviz"
)

const (
	availableRow = 0 // rows of the "available" table
	workRow      = 1
)

type banker struct {
	t          *algoviz.Tracer
	allocation *algoviz.Grid
	processes  []string
	n          int
	m          int
	need       *algoviz.Grid
	available  *algoviz.Grid
	sequence   *algoviz.Queue[int]
	marked     [][]bool // need cells that carry a mark
}

func newBanker(t *algoviz.Tracer, allocation, maximum *algoviz.Grid, available []int,
	processes, resources []string) *banker {
	b := &banker{}
	b.t = t
	b.allocation = allocation
	b.processes = processes
	b.n = allocation.Rows()
	b.m = allocation.Cols()
	b.need = t.Table("need", processes, resources)
	b.available = t.Table("available", []string{"available", "work"}, resources)
	b.sequence = t.Queue("safe sequence")
	b.marked = make([][]bool, b.n)
	for i := range b.marked {
		b.marked[i] = make([]bool, b.m)
	}
	for i := 0; i < b.n; i++ {
		for r := 0; r < b.m; r++ {
			most := maximum.Get(i, r)
			held := allocation.Get(i, r)
			b.need.Set(i, r, most-held) // what process i may still ask for
		}
	}
	for r := 0; r < b.m; r++ {
		b.available.Set(availableRow, r, available[r])
	}
	return b
}

func (b *banker) resources() int {
	return b.m
}

// isSafe looks for an order in which every process can finish. Work starts as what is available;
// a process whose need fits in it can finish, and then its allocation joins the work.
func (b *banker) isSafe() bool {
	b.clearMarks()
	for !b.sequence.Empty() {
		b.sequence.Pop()
	}
	for r := 0; r < b.m; r++ {
		b.available.Set(workRow, r, b.available.Value(availableRow, r))
	}
	finished := make([]bool, b.n)
	count := 0
	progress := true
	for progress {
		progress = false
		for i := 0; i < b.n; i++ {
			if finished[i] || !b.fits(i) {
				continue
			}
			for r := 0; r < b.m; r++ {
				work := b.available.Value(workRow, r)
				held := b.allocation.Get(i, r)
				b.available.Set(workRow, r, work+held) // P_i finishes and releases everything
				b.mark(i, r, "done")
			}
			finished[i] = true
			b.sequence.Push(i)
			count++
			progress = true
		}
	}
	return count == b.n
}

// fits reports whether process i's remaining need fits in the work vector.
func (b *banker) fits(i int) bool {
	for r := 0; r < b.m; r++ {
		needed := b.need.Get(i, r)
		work := b.available.Value(workRow, r)
		if needed > work {
			b.mark(i, r, "frontier") // short of this resource, for now
			return false
		}
	}
	return true
}

// request is process i asking for amounts. Grant it only if it stays within i's claim, is available
// now, and leaves the system in a safe state.
func (b *banker) request(i int, amounts []int) bool {
	name := b.processes[i]
	for r := 0; r < b.m; r++ {
		if amounts[r] > b.need.Value(i, r) {
			b.t.Note(name + " asks for more than its maximum claim: an error, refused")
			return false
		}
	}
	for r := 0; r < b.m; r++ {
		if amounts[r] > b.available.Value(availableRow, r) {
			b.t.Note("Not enough is available now: " + name + " must wait")
			return false
		}
	}
	b.move(i, amounts, 1) // pretend to grant it
	if b.isSafe() {
		b.t.Note("Still safe: " + name + "'s request is granted")
		return true
	}
	b.t.Note("No safe order would remain: " + name + " must wait, and the request is rolled back")
	b.move(i, amounts, -1)
	return false
}

// move hands amounts to process i (sign 1) or takes them back (sign -1).
func (b *banker) move(i int, amounts []int, sign int) {
	for r := 0; r < b.m; r++ {
		delta := sign * amounts[r]
		if delta == 0 {
			continue
		}
		b.available.Set(availableRow, r, b.available.Value(availableRow, r)-delta)
		b.allocation.Set(i, r, b.allocation.Value(i, r)+delta)
		b.need.Set(i, r, b.need.Value(i, r)-delta)
	}
}

func (b *banker) mark(i, r int, state string) {
	b.need.Mark(i, r, state)
	b.marked[i][r] = true
}

func (b *banker) clearMarks() {
	for i := 0; i < b.n; i++ {
		for r := 0; r < b.m; r++ {
			if b.marked[i][r] {
				b.need.Mark(i, r, "idle")
				b.marked[i][r] = false
			}
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Can finish")
	t.Legend("frontier", "Short")
	t.Legend("target", "Granted")
	t.Legend("rejected", "Refused")
	allocation := t.Grid("allocation", input.Get("allocation"))
	maximum := t.Grid("max", input.Get("max"))
	processes := input.Get("allocation").Get("row_labels").Strs()
	resources := input.Get("allocation").Get("col_labels").Strs()
	bank := newBanker(t, allocation, maximum, input.Get("available").Ints(), processes, resources)
	requests := input.Get("requests").Items()
	rows := []string{}
	for _, request := range requests {
		rows = append(rows, processes[request.At(0).Int()])
	}
	table := t.Table("requests", rows, resources)
	for k := 0; k < len(requests); k++ {
		amounts := requests[k].At(1).Ints()
		for r := 0; r < bank.resources(); r++ {
			table.Set(k, r, amounts[r])
		}
	}

	if bank.isSafe() {
		t.Note("The starting state is safe")
	} else {
		t.Note("The starting state is not safe: no order lets every process finish")
	}
	for k := 0; k < len(requests); k++ {
		process := requests[k].At(0).Int()
		amounts := requests[k].At(1).Ints()
		for r := 0; r < bank.resources(); r++ {
			table.Mark(k, r, "active")
		}
		granted := bank.request(process, amounts)
		for r := 0; r < bank.resources(); r++ {
			if granted {
				table.Mark(k, r, "target")
			} else {
				table.Mark(k, r, "rejected")
			}
		}
	}
}
