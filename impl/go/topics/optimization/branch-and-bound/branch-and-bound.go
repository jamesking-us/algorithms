// Branch and bound for the 0/1 knapsack: search the tree of take-or-skip choices, pruning every branch whose
// bound cannot beat the best packing found.
package branchandbound

import (
	"slices"
	"strconv"

	"algoviz"
)

// knapsack holds items already sorted by value per unit of weight, and the search over them.
type knapsack struct {
	items     *algoviz.Grid
	nodes     *algoviz.Nodes
	t         *algoviz.Tracer
	labels    []string
	weights   []int
	values    []int
	capacity  int
	taken     []bool // the choices on the way down to the node being explored
	best      int    // the incumbent: the most valuable packing found so far (the empty one to begin with)
	bestTaken []bool // the choices on the way down to it
}

// byValuePerWeight gives item numbers, the most valuable per unit of weight first. Equal ratios keep
// their input order.
func byValuePerWeight(weights, values []int) []int {
	order := make([]int, len(weights))
	for k := range order {
		order[k] = k
	}
	for i := 1; i < len(order); i++ {
		// values[a] / weights[a] > values[b] / weights[b], compared without division
		for k := i; k > 0 && values[order[k]]*weights[order[k-1]] > values[order[k-1]]*weights[order[k]]; k-- {
			order[k], order[k-1] = order[k-1], order[k]
		}
	}
	return order
}

// bound is the fractional relaxation: fill the room left greedily and take a fraction of the first item
// that does not fit. No packing below this node can be worth more. Values are whole numbers, so the bound
// is rounded down.
func (s *knapsack) bound(level, weight, value int) int {
	room := s.capacity - weight
	total := value
	k := level
	for k < len(s.weights) && s.weights[k] <= room {
		room -= s.weights[k]
		total += s.values[k]
		k++
	}
	if k < len(s.weights) {
		total += s.values[k] * room / s.weights[k]
	}
	return total
}

// search explores the node that has decided the first level items, holding this weight and value.
func (s *knapsack) search(node *algoviz.Node, level, weight, value int) {
	node.Mark("active")
	if value > s.best {
		// Every node is a packing that fits: the items taken so far.
		s.best = value
		s.bestTaken = slices.Clone(s.taken)
		s.t.Set("best", s.best)
	}
	if level == len(s.weights) {
		node.Mark("visited")
		return
	}
	limit := s.bound(level, weight, value)
	node.Note("≤" + strconv.Itoa(limit))
	if limit == value {
		// No item below fits in the room left, so this node's packing is the best its branch holds.
		s.t.Note("Nothing more fits below this node: its packing is complete")
		node.Mark("visited")
		return
	}
	if limit <= s.best {
		s.t.Note("Bound " + strconv.Itoa(limit) + " cannot beat the best packing, " + strconv.Itoa(s.best) + ": prune")
		node.Mark("rejected")
		return
	}

	s.items.Mark(level, 0, "active")
	label := s.labels[level]
	if weight+s.weights[level] <= s.capacity {
		withItem := value + s.values[level]
		take := s.nodes.Create(withItem, "+"+label+" "+strconv.Itoa(withItem))
		node.SetLeft(take)
		s.taken = append(s.taken, true)
		s.search(take, level+1, weight+s.weights[level], withItem)
		s.taken = s.taken[:len(s.taken)-1]
	} else {
		// Taking the item would break the weight limit: that branch does not exist.
		heavy := s.nodes.Create(value, "+"+label+" over")
		node.SetLeft(heavy)
		heavy.Mark("rejected")
	}
	skip := s.nodes.Create(value, "-"+label+" "+strconv.Itoa(value))
	node.SetRight(skip)
	s.taken = append(s.taken, false)
	s.search(skip, level+1, weight, value)
	s.taken = s.taken[:len(s.taken)-1]
	s.items.Mark(level, 0, "idle")
	node.Mark("visited")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	given := input.Get("items").Items()
	capacity := input.Get("capacity").Int()
	givenWeights := make([]int, len(given))
	givenValues := make([]int, len(given))
	for k := range given {
		givenWeights[k] = given[k].Get("weight").Int()
		givenValues[k] = given[k].Get("value").Int()
	}
	order := byValuePerWeight(givenWeights, givenValues)
	labels := make([]string, len(order))
	weights := make([]int, len(order))
	values := make([]int, len(order))
	for r := range order {
		labels[r] = given[order[r]].Get("label").Str()
		weights[r] = givenWeights[order[r]]
		values[r] = givenValues[order[r]]
	}
	items := t.Table("items", labels, []string{"weight", "value", "value per weight"})
	for r := range order {
		items.Set(r, 0, weights[r])
		items.Set(r, 1, values[r])
		items.SetReal(r, 2, float64(values[r])/float64(weights[r]))
	}
	t.Set("capacity", capacity)
	t.Legend("rejected", "Pruned")
	t.Legend("path", "Best packing")
	nodes := t.Nodes("search tree", "tree")
	k := &knapsack{items: items, nodes: nodes, t: t, labels: labels, weights: weights, values: values, capacity: capacity}
	t.Set("best", 0)
	root := nodes.Create(0, "start 0")
	k.search(root, 0, 0, 0)

	// The answer: the path from the root down to the node that set the final incumbent.
	node := root
	node.Mark("path")
	for _, took := range k.bestTaken {
		if took {
			node = node.Left()
		} else {
			node = node.Right()
		}
		node.Mark("path")
	}
	t.Note("Best packing: value " + strconv.Itoa(k.best))
}
