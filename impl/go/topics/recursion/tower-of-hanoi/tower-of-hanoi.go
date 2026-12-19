// Tower of Hanoi: move a tower of discs to another peg, one disc at a time, never onto a smaller disc.
package towerofhanoi

import "algoviz"

var names = []string{"A", "B", "C"}

// hanoi moves the top discs from source to target, resting discs on spare along the way.
func hanoi(pegs *algoviz.Pegs, t *algoviz.Tracer, discs, source, target, spare int) {
	if discs == 0 {
		return
	}
	t.Enter("hanoi", "discs", discs, "source", names[source], "target", names[target])
	// Clear the way: everything above the largest of these discs goes to the spare peg.
	hanoi(pegs, t, discs-1, source, spare, target)
	pegs.Move(source, target)
	// Bring the smaller discs back on top of it.
	hanoi(pegs, t, discs-1, spare, target, source)
	t.Exit()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	discs := input.Get("discs").Int()
	pegs := t.Pegs("towers", names, discs)
	hanoi(pegs, t, discs, 0, 2, 1)
}
