// Josephus problem: n people stand in a circle and every k-th one leaves. Who is left?
//
// First by simulation on a circular linked list, then by the recurrence J(n) = (J(n - 1) + k) mod n.
package josephusproblem

import (
	"strconv"

	"algoviz"
)

// simulate seats people 0 to n - 1 in a ring, then goes round removing every k-th. Returns the survivor's seat.
func simulate(people *algoviz.Nodes, n, k int, removed *algoviz.List[int]) int {
	tail := people.Create(0)
	tail.SetNext(tail) // one person alone is a ring
	people.Pointer("tail", tail)
	for seat := 1; seat < n; seat++ {
		person := people.Create(seat)
		person.SetNext(tail.Next())
		tail.SetNext(person)
		tail = person
		people.Pointer("tail", tail)
	}

	prev := tail // counting starts at the person after prev
	people.Pointer("prev", prev)
	for round := 0; round < n-1; round++ {
		for step := 0; step < k-1; step++ {
			prev = prev.Next() // these people count and stay
			people.Pointer("prev", prev)
		}
		victim := prev.Next() // the k-th person leaves
		victim.Mark("rejected")
		seat := victim.Value()
		removed.Append(seat)
		prev.SetNext(victim.Next())
		if victim == tail {
			tail = prev
			people.Pointer("tail", tail)
		}
		people.Free(victim)
	}
	people.Drop("prev")
	tail.Mark("done")
	return tail.Value()
}

// josephus is the survivor's seat in a circle of n, counting seats from where the counting starts.
func josephus(survivor *algoviz.Grid, t *algoviz.Tracer, n, k int) int {
	t.Enter("josephus", "n", n, "k", k)
	position := 0 // with n == 1 the only person survives
	if n > 1 {
		// The first to leave is seat (k - 1) mod n. Counting then starts again k seats on,
		// in a circle of n - 1: the answer for n - 1, shifted by k.
		position = (josephus(survivor, t, n-1, k) + k) % n
	}
	survivor.Set(0, n-1, position)
	t.Exit()
	return position
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	n := input.Get("n").Int()
	k := input.Get("k").Int()
	t.Legend("rejected", "Leaving")
	t.Legend("done", "Survivor")
	people := t.Nodes("circle", "list")
	removed := t.List("removed")
	seat := simulate(people, n, k, removed)
	t.Set("simulation", seat)

	var columns []string
	for m := 1; m <= n; m++ {
		columns = append(columns, strconv.Itoa(m))
	}
	survivor := t.Table("J", []string{"J(n)"}, columns)
	position := josephus(survivor, t, n, k)
	survivor.Mark(0, n-1, "done")
	t.Set("recurrence", position)
}
