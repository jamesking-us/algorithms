// The power of two choices: balls (requests) are placed in bins (servers) one at a time. Placing
// each ball in a random bin leaves some bins far fuller than average. Looking at two random bins
// and taking the less loaded one brings the fullest bin down to near the average, almost as well
// as always taking the least loaded bin of all, which needs to know every load. When the loads a
// dispatcher sees are stale, refreshed only every few balls, "least loaded" sends a whole batch to
// the same bin, while two random choices spread it.
package poweroftwochoices

import (
	"fmt"
	"slices"
	"strconv"

	"algoviz"
)

var strategies = []string{"random", "two choices", "least loaded"}

// least is the bin with the smallest load; the first such bin on a tie.
func least(loads []int) int {
	best := 0
	for b := 1; b < len(loads); b++ {
		if loads[b] < loads[best] {
			best = b
		}
	}
	return best
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	bins := input.Get("bins").Int()
	balls := input.Get("balls").Int()
	stale := input.Get("stale").Int() // loads are refreshed every `stale` balls; 1 is fresh
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	t.Legend("target", "Fullest bin")
	var labels []string
	for b := 0; b < bins; b++ {
		labels = append(labels, strconv.Itoa(b))
	}
	var arrays []*algoviz.Array
	for _, name := range strategies {
		arrays = append(arrays, t.LabelledArray(name, make([]int, bins), labels))
	}
	chart := t.Plot("fullest bin", strategies, "balls placed", "balls in the fullest bin", algoviz.Steps(strategies...))
	chart.Reference("average at the end", float64(balls)/float64(bins))
	count := len(strategies)
	loads := make([][]int, count)
	seen := make([][]int, count) // the loads as the dispatcher last saw them
	for s := range loads {
		loads[s] = make([]int, bins)
	}
	fullest := []int{0, 0, 0}
	top := []int{-1, -1, -1} // a bin holding that many, marked
	for _, name := range strategies {
		chart.Add(name, 0, 0)
	}
	for ball := 0; ball < balls; ball++ {
		if ball%stale == 0 {
			if ball == stale && stale > 1 {
				t.Note(fmt.Sprintf("The loads are refreshed. Until now least loaded sent every ball to bin %d: "+
					"on loads up to %d balls old it looked the emptiest every time", least(seen[2]), stale))
			}
			for s := range loads {
				seen[s] = slices.Clone(loads[s])
			}
		}
		first := prng.NextInt(bins)
		second := prng.NextInt(bins - 1)
		if second >= first {
			second++ // two different bins
		}
		arrays[1].Pointer("first", first)
		arrays[1].Pointer("second", second)
		other := prng.NextInt(bins)
		twoChoices := second
		if seen[1][first] <= seen[1][second] {
			twoChoices = first
		}
		chosen := []int{other, twoChoices, least(seen[2])}
		for s := 0; s < count; s++ {
			b := chosen[s]
			loads[s][b]++
			load := loads[s][b]
			arrays[s].Set(b, load)
			if load > fullest[s] {
				fullest[s] = load
				chart.Add(strategies[s], float64(ball+1), float64(fullest[s]))
				if top[s] != b {
					if top[s] >= 0 {
						arrays[s].Mark(top[s], "idle")
					}
					arrays[s].Mark(b, "target")
					top[s] = b
				}
			}
		}
	}
	arrays[1].Pointer("first", -1)
	arrays[1].Pointer("second", -1)
	for s := 0; s < count; s++ {
		chart.Add(strategies[s], float64(balls), float64(fullest[s]))
	}
	t.Note(fmt.Sprintf("%d balls in %d bins. Fullest bin: random %d, two choices %d, least loaded %d",
		balls, bins, fullest[0], fullest[1], fullest[2]))
}
