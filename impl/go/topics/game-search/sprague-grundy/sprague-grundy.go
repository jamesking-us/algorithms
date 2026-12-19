// Sprague-Grundy theory for a subtraction game: a move takes one of a fixed set of amounts from a
// heap. The Grundy number of a heap is the mex (minimum excluded value) of the Grundy numbers one
// move away, and a sum of heaps is lost for the player to move exactly when the XOR of their Grundy
// numbers is 0.
package spraguegrundy

import (
	"slices"
	"strconv"

	"algoviz"
)

// grundyNumbers computes the Grundy number of every heap size from 0 to largest. Row n of the
// reached table shows which Grundy numbers the moves from a heap of n reach, and by which move.
func grundyNumbers(moves []int, largest int, t *algoviz.Tracer) *algoviz.Array {
	grundy := t.Array("grundy", make([]int, largest+1))
	// A heap has at most len(moves) options, so its Grundy number is at most len(moves).
	var rows, cols []string
	for n := 0; n <= largest; n++ {
		rows = append(rows, strconv.Itoa(n))
	}
	for g := 0; g <= len(moves); g++ {
		cols = append(cols, strconv.Itoa(g))
	}
	reached := t.Table("reached", rows, cols)
	for n := 0; n <= largest; n++ {
		grundy.Pointer("n", n)
		seen := make([]bool, len(moves)+1)
		for _, s := range moves {
			if s <= n {
				g := grundy.Get(n - s) // the heap left after taking s
				if !seen[g] {
					seen[g] = true
					reached.SetText(n, g, "-"+strconv.Itoa(s))
				}
			}
		}
		mex := 0
		for seen[mex] {
			mex++
		}
		reached.Mark(n, mex, "target")
		grundy.Set(n, mex)
		if mex == 0 {
			grundy.Mark(n, "rejected") // every move from here reaches a heap with Grundy number > 0
		}
	}
	grundy.Pointer("n", -1)
	return grundy
}

// winningMove XORs the Grundy numbers of the heaps. If the XOR is not 0, it makes a move that
// brings it to 0 and returns the heap it was made on; otherwise it returns -1: every move loses.
func winningMove(moves []int, heaps, grundy *algoviz.Array, t *algoviz.Tracer) int {
	total := 0
	for i := 0; i < heaps.Len(); i++ {
		size := heaps.Get(i)
		g := grundy.Get(size)
		total ^= g
		t.Set("XOR", total)
	}
	if total == 0 {
		t.Note("The XOR is 0: whatever the player to move does, the opponent can bring it back to 0. This is lost")
		return -1
	}
	for i := 0; i < heaps.Len(); i++ {
		size := heaps.Peek(i)
		g := grundy.Peek(size)
		want := g ^ total // the Grundy number this heap must have to make the XOR 0
		if want < g {     // the mex property guarantees a move to every smaller Grundy number
			for _, s := range moves {
				if s <= size && grundy.Get(size-s) == want {
					heaps.Set(i, size-s)
					heaps.Mark(i, "path")
					t.Set("XOR", 0)
					t.Note("Take " + strconv.Itoa(s) + " from heap " + strconv.Itoa(i) + ": its Grundy number goes from " +
						strconv.Itoa(g) + " to " + strconv.Itoa(want) + " and the XOR to 0")
					return i
				}
			}
		}
	}
	return -1 // unreachable when the XOR is not 0
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Mex")
	t.Legend("rejected", "Lost for the mover")
	t.Legend("path", "Winning move")
	moves := input.Get("moves").Ints()
	sizes := input.Get("heaps").Ints()
	heaps := t.Array("heaps", sizes)
	grundy := grundyNumbers(moves, slices.Max(sizes), t)
	winningMove(moves, heaps, grundy, t)
}
