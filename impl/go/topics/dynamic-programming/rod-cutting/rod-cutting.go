// Rod cutting: cut a rod into pieces that sell for the most in total.
package rodcutting

import "algoviz"

// solve takes price[k], what a piece of length k sells for; price[0] is 0.
//
// It returns the lengths of the pieces that earn the most from a rod of length price.Len() - 1.
func solve(price *algoviz.Array, t *algoviz.Tracer) []int {
	n := price.Len() - 1
	dp := t.Array("dp", make([]int, n+1))   // dp[length]: the most a rod of that length can earn
	cut := t.Array("cut", make([]int, n+1)) // cut[length]: the piece to cut off first to earn it

	for length := 1; length <= n; length++ {
		dp.Pointer("length", length)
		best := -1
		bestPiece := 0
		for piece := 1; piece <= length; piece++ {
			sold := price.Get(piece)
			rest := dp.Get(length - piece)
			if sold+rest > best {
				best = sold + rest
				bestPiece = piece
			}
		}
		dp.Set(length, best)
		cut.Set(length, bestPiece)
	}
	revenue := dp.Get(n)
	t.Set("revenue", revenue)

	// Walk back: cut off the recorded first piece, then do the same with what is left.
	var pieces []int
	remaining := n
	for remaining > 0 {
		piece := cut.Get(remaining)
		cut.Mark(remaining, "path")
		pieces = append(pieces, piece)
		remaining -= piece
	}
	return pieces
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prices := append([]int{0}, input.Get("prices").Ints()...)
	solve(t.Array("price", prices), t)
}
