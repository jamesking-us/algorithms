// Coin change: the fewest coins that add up to an amount, built up from smaller amounts.
package coinchange

import "algoviz"

// solve returns a shortest list of coins that add up to amount, and false if no list does.
func solve(coins *algoviz.Array, amount int, t *algoviz.Tracer) ([]int, bool) {
	impossible := amount + 1 // every coin is worth at least 1, so no real answer uses this many
	unknown := make([]int, amount+1)
	for a := range unknown {
		unknown[a] = impossible
	}
	unknown[0] = 0
	dp := t.Array("dp", unknown)                   // dp[a]: the fewest coins that make a
	used := t.Array("used", make([]int, amount+1)) // used[a]: the coin added last to make a

	for a := 1; a <= amount; a++ {
		dp.Pointer("amount", a)
		best := impossible
		bestCoin := 0
		for k := 0; k < coins.Len(); k++ {
			coin := coins.Get(k)
			if coin <= a {
				candidate := dp.Get(a-coin) + 1 // make a - coin, then add this coin
				if candidate < best {
					best = candidate
					bestCoin = coin
				}
			}
		}
		if best < impossible {
			dp.Set(a, best)
			used.Set(a, bestCoin)
		} else {
			dp.Mark(a, "rejected")
		}
	}

	fewest := dp.Get(amount)
	if fewest == impossible {
		t.Note("No combination of these coins makes the amount")
		return nil, false
	}
	t.Set("fewest coins", fewest)

	// Walk back: each step removes the coin that was added last.
	var chosen []int
	remaining := amount
	for remaining > 0 {
		coin := used.Get(remaining)
		used.Mark(remaining, "path")
		chosen = append(chosen, coin)
		remaining -= coin
	}
	return chosen, true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(t.Array("coins", input.Get("coins").Ints()), input.Get("amount").Int(), t)
}
