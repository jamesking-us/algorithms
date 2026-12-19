// Bin packing: put items into as few bins of a fixed capacity as possible. Four quick rules (next fit, first
// fit, best fit, first fit decreasing) against the lower bound and the true optimum, found by exhaustive search
// on these small inputs.
package binpacking

import (
	"slices"
	"strconv"

	"algoviz"
)

var rules = []string{"next fit", "first fit", "best fit", "first fit decreasing"}

// chooseBin gives the open bin the item goes into under the rule, or -1 to open a new bin. space is the
// room left in each.
func chooseBin(rule string, space []int, size int) int {
	if rule == "next fit" {
		last := len(space) - 1
		if last >= 0 && space[last] >= size {
			return last // only the newest bin is still open
		}
		return -1
	}
	choice := -1
	for b := range space {
		if space[b] >= size {
			if rule != "best fit" {
				return b // first fit: the first bin with room
			}
			if choice == -1 || space[b] < space[choice] {
				choice = b // best fit: the bin with the least room that is still enough
			}
		}
	}
	return choice
}

// largestFirst gives the positions of the items, largest first, ties in input order (insertion sort).
func largestFirst(sizes []int) []int {
	order := make([]int, len(sizes))
	for i := range order {
		order[i] = i
	}
	for i := 1; i < len(order); i++ {
		k := i
		for k > 0 && sizes[order[k-1]] < sizes[order[k]] {
			order[k-1], order[k] = order[k], order[k-1]
			k--
		}
	}
	return order
}

// inOrder gives the sizes in the order the rule takes them: first fit decreasing sorts them first.
func inOrder(rule string, sizes []int) []int {
	if rule != "first fit decreasing" {
		return slices.Clone(sizes)
	}
	order := largestFirst(sizes)
	sorted := make([]int, len(sizes))
	for i := range order {
		sorted[i] = sizes[order[i]]
	}
	return sorted
}

// pack places the items in order, by the rule. Returns the number of bins. view, if given, draws each step.
func pack(rule string, sizes []int, capacity int, v *view) int {
	var space []int
	for i := range sizes {
		if v != nil {
			v.items.Pointer("item", i)
		}
		size := sizes[i]
		if v != nil {
			size = v.items.Get(i)
		}
		b := chooseBin(rule, space, size)
		if b == -1 {
			space = append(space, capacity)
			b = len(space) - 1
			if v != nil {
				v.openBin(b)
			}
		}
		if v != nil {
			v.place(i, b, capacity-space[b], size)
		}
		space[b] = space[b] - size
	}
	if v != nil {
		v.items.Pointer("item", -1)
	}
	return len(space)
}

// fewestBins is the optimum, by trying every bin for every item, largest first, and cutting off branches
// that cannot win.
func fewestBins(sizes []int, capacity int) int {
	ascending := slices.Clone(sizes)
	slices.Sort(ascending)
	order := make([]int, len(ascending))
	for i := range order {
		order[i] = ascending[len(order)-1-i]
	}
	best := len(order)
	var space []int
	placeRest(order, capacity, 0, &space, &best)
	return best
}

func placeRest(order []int, capacity, i int, space *[]int, best *int) {
	if len(*space) >= *best {
		return
	}
	if i == len(order) {
		*best = len(*space)
		return
	}
	for b := 0; b < len(*space); b++ {
		if (*space)[b] >= order[i] {
			(*space)[b] -= order[i]
			placeRest(order, capacity, i+1, space, best)
			(*space)[b] += order[i]
		}
	}
	*space = append(*space, capacity-order[i])
	placeRest(order, capacity, i+1, space, best)
	*space = (*space)[:len(*space)-1]
}

// view is the bins drawn on a plane: an outline per bin and a shaded box per item, with its label.
type view struct {
	plane    *algoviz.Plane
	capacity int
	labels   []string
	items    *algoviz.Array
	opened   int
	placed   []string
	points   []int
}

func (v *view) openBin(b int) {
	c := float64(v.capacity)
	x := float64(b)
	v.plane.Path("bin "+strconv.Itoa(b+1), [][2]float64{{x + 0.05, 0.0}, {x + 0.95, 0.0}, {x + 0.95, c}, {x + 0.05, c}},
		true, nil)
	v.opened++
}

func (v *view) place(i, b, level, size int) {
	name := v.labels[i]
	x := float64(b)
	y := float64(level)
	v.plane.FilledPath(name, [][2]float64{{x + 0.15, y + 0.1}, {x + 0.85, y + 0.1},
		{x + 0.85, y + float64(size) - 0.1}, {x + 0.15, y + float64(size) - 0.1}}, "visited")
	v.points = append(v.points, v.plane.AddPoint(x+0.5, y+float64(size)/2.0, name+" "+strconv.Itoa(size), "dot"))
	v.placed = append(v.placed, name)
}

// clear empties every bin before the next rule runs.
func (v *view) clear() {
	v.plane.RemoveAll(v.points)
	for _, name := range v.placed {
		v.plane.Path(name, nil, false, nil)
	}
	for b := 0; b < v.opened; b++ {
		v.plane.Path("bin "+strconv.Itoa(b+1), nil, false, nil)
	}
	v.points = nil
	v.placed = nil
	v.opened = 0
}

// binPacking packs the items by each rule in turn and returns the number of bins each one used.
func binPacking(sizes []int, capacity int, t *algoviz.Tracer) []int {
	n := len(sizes)
	var labels []string
	for i := 0; i < n; i++ {
		labels = append(labels, string(rune('a'+i)))
	}
	widest := 0
	for _, rule := range rules {
		widest = max(widest, pack(rule, inOrder(rule, sizes), capacity, nil))
	}
	plane := t.Plane("bins", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(widest)+
		", \"y_min\": 0, \"y_max\": "+strconv.Itoa(capacity)+", \"x_label\": \"bin\", \"y_label\": \"space used\"}"))
	rows := slices.Clone(rules)
	rows = append(rows, "lower bound", "optimum")
	table := t.Table("bins used", rows, []string{"bins"})
	total := 0
	for _, size := range sizes {
		total += size
	}
	lower := (total + capacity - 1) / capacity
	table.Set(4, 0, lower)
	t.Note("Total size " + strconv.Itoa(total) + ", capacity " + strconv.Itoa(capacity) +
		": no packing can use fewer than " + strconv.Itoa(lower) + " bins")
	v := &view{plane: plane, capacity: capacity, labels: labels}
	v.items = t.LabelledArray("items", sizes, labels)
	var used []int
	for _, rule := range rules {
		if rule == "first fit decreasing" {
			order := largestFirst(sizes)
			var sortedLabels []string
			sortedSizes := make([]int, n)
			for i := 0; i < n; i++ {
				sortedLabels = append(sortedLabels, labels[order[i]])
				sortedSizes[i] = sizes[order[i]]
			}
			v.labels = sortedLabels
			v.items = t.LabelledArray("items, largest first", sortedSizes, sortedLabels)
			t.Note("First fit decreasing: sort the items, largest first, then use first fit")
		}
		if rule != rules[0] {
			v.clear()
		}
		t.Set("rule", rule)
		current := make([]int, n)
		for i := 0; i < n; i++ {
			current[i] = v.items.Peek(i)
		}
		count := pack(rule, current, capacity, v)
		table.Set(len(used), 0, count)
		used = append(used, count)
	}
	best := fewestBins(sizes, capacity)
	table.Set(5, 0, best)
	for row := 0; row < 4; row++ {
		state := "rejected"
		if used[row] == best {
			state = "done"
		}
		table.Mark(row, 0, state)
	}
	t.Note("Trying every placement finds " + strconv.Itoa(best) + " bins. Next fit used " + strconv.Itoa(used[0]) +
		", first fit " + strconv.Itoa(used[1]) + ", best fit " + strconv.Itoa(used[2]) + ", first fit decreasing " +
		strconv.Itoa(used[3]))
	return used
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Optimal")
	t.Legend("rejected", "More than optimal")
	binPacking(input.Get("items").Ints(), input.Get("capacity").Int(), t)
}
