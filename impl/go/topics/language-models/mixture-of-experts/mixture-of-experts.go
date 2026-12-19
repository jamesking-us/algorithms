// Mixture-of-experts routing: a layer holds several expert networks, and a small gate scores every
// expert for every token. Each token is sent only to its two best experts, whose gate weights are
// renormalised to add up to 1. If the gate favours one expert that expert does almost all the work;
// a capacity limit sends the overflow to each token's next choice and evens the load.
//
// The gate scores are given in the input and the experts themselves are not run: the routing is the
// real mechanism, the numbers are made up.
package mixtureofexperts

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const top = 2 // experts per token

// ranking lists the experts from highest gate score to lowest; equal scores keep their order.
func ranking(scores []float64) []int {
	var order []int
	for e := range scores {
		at := len(order)
		for at > 0 && scores[order[at-1]] < scores[e] {
			at--
		}
		order = slices.Insert(order, at, e)
	}
	return order
}

// weightsOf is a softmax over the chosen experts only, in whole percent that add up to 100.
func weightsOf(scores []float64, chosen []int) []int {
	if len(chosen) == 0 {
		return nil
	}
	raised := make([]float64, len(chosen))
	for k := range raised {
		raised[k] = fmath.Exp(scores[chosen[k]] - scores[chosen[0]])
	}
	total := 0.0
	for _, value := range raised {
		total += value
	}
	percent := make([]int, len(raised))
	sum := 0
	for k := range raised {
		percent[k] = int(math.Floor(raised[k]/total*100.0 + 0.5))
		sum += percent[k]
	}
	percent[0] += 100 - sum // rounding may leave the sum one off: the best expert absorbs it
	return percent
}

// route sends each token, in order, to its best experts that still have room. Returns each token's experts.
func route(gate *algoviz.Grid, names []string, capacity int, weights *algoviz.Grid, load *algoviz.Array,
	t *algoviz.Tracer) [][]int {
	tokens := gate.Rows()
	experts := gate.Cols()
	counts := make([]int, experts)
	var routes [][]int
	moved := 0
	dropped := 0
	for i := 0; i < tokens; i++ {
		t.Set("token", names[i])
		scores := make([]float64, experts)
		for e := 0; e < experts; e++ {
			scores[e] = gate.RealValue(i, e)
		}
		var chosen []int
		overflowed := false
		for _, e := range ranking(scores) {
			if len(chosen) == top {
				break
			}
			if capacity > 0 && counts[e] == capacity {
				gate.Mark(i, e, "rejected") // this expert is full: fall through to the next choice
				overflowed = true
				continue
			}
			chosen = append(chosen, e)
			if overflowed {
				gate.Mark(i, e, "frontier")
			} else {
				gate.Mark(i, e, "done")
			}
			counts[e]++
			load.Set(e, counts[e])
		}
		if overflowed {
			moved++
			t.Set("tokens moved to a later choice", moved)
		}
		if len(chosen) < top {
			dropped += top - len(chosen)
			t.Set("places left unfilled", dropped)
		}
		percent := weightsOf(scores, chosen)
		for k := range chosen {
			weights.Set(i, chosen[k], percent[k])
		}
		routes = append(routes, chosen)
	}
	return routes
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "One of the token's two best experts")
	t.Legend("rejected", "Expert full")
	t.Legend("frontier", "A later choice, taken after an overflow")
	t.Legend("pivot", "Busiest expert")
	gate := t.Grid("gate scores", input.Get("gate"))
	tokens := input.Get("gate").Get("row_labels").Strs()
	experts := input.Get("gate").Get("col_labels").Strs()
	weights := t.Table("weights in percent", tokens, experts)
	load := t.Array("tokens per expert", make([]int, len(experts)))
	capacity := input.Get("capacity").Int()
	if capacity > 0 {
		t.Set("capacity per expert", capacity)
	}
	routes := route(gate, tokens, capacity, weights, load, t)
	busiest := 0
	for e := range experts {
		if load.Peek(e) > load.Peek(busiest) {
			busiest = e
		}
	}
	slots := 0
	for _, chosen := range routes {
		slots += len(chosen)
	}
	if load.Peek(busiest)*len(experts) > slots {
		load.Mark(busiest, "pivot")
	}
	more := ""
	if slots%len(experts) != 0 {
		more = " or " + strconv.Itoa(slots/len(experts)+1)
	}
	t.Note(experts[busiest] + " handles " + strconv.Itoa(load.Peek(busiest)) + " of the " + strconv.Itoa(slots) +
		" token-expert pairs; an even split would give each expert " + strconv.Itoa(slots/len(experts)) + more)
}
