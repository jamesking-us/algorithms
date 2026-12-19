// Box stacking: the tallest stack of boxes, each base strictly smaller in both directions than the one below.
//
// Every box may be used in any of its three rotations, as often as wanted. Sort the rotations by base,
// widest first, and the problem becomes a longest increasing subsequence weighted by height.
package boxstacking

import (
	"cmp"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const heightCol, widthCol, depthCol, bestCol = 0, 1, 2, 3 // the columns of the table

// rotation is one way up of a box: its height, and its base with width no more than depth.
type rotation struct {
	height, width, depth int
	name                 string
}

// rotations gives each box three ways up, widest base first. The rotations of box A are called
// A1, A2 and A3.
func rotations(boxes algoviz.JSON) []rotation {
	var found []rotation
	for b := 0; b < boxes.Len(); b++ {
		x := boxes.At(b).At(0).Int()
		y := boxes.At(b).At(1).Int()
		z := boxes.At(b).At(2).Int()
		ways := [3][3]int{{x, y, z}, {y, x, z}, {z, x, y}}
		for r := 0; r < 3; r++ {
			p := ways[r][1]
			q := ways[r][2]
			found = append(found, rotation{ways[r][0], min(p, q), max(p, q), string(rune('A'+b)) + strconv.Itoa(r+1)})
		}
	}
	// Stable: rotations with the same base keep the order in which they were made.
	slices.SortStableFunc(found, func(a, b rotation) int {
		if c := cmp.Compare(b.width, a.width); c != 0 {
			return c
		}
		return cmp.Compare(b.depth, a.depth)
	})
	return found
}

// solve fills in the tallest stack with each rotation on top. It returns the rows of a tallest
// stack, bottom first.
func solve(table *algoviz.Grid, t *algoviz.Tracer) []int {
	n := table.Rows()
	below := make([]int, n) // the rotation under row i in its tallest stack, or -1 if it stands on the floor
	for i := 0; i < n; i++ {
		below[i] = -1
		height := table.Get(i, heightCol)
		width := table.Get(i, widthCol)
		depth := table.Get(i, depthCol)
		best := height           // on the floor
		for j := 0; j < i; j++ { // only rows above have a wider base
			belowWidth := table.Get(j, widthCol)
			belowDepth := table.Get(j, depthCol)
			if belowWidth > width && belowDepth > depth {
				candidate := table.Get(j, bestCol) + height // on top of the best stack ending in rotation j
				if candidate > best {
					best = candidate
					below[i] = j
				}
			}
		}
		table.Set(i, bestCol, best)
	}

	top := 0
	for i := 1; i < n; i++ {
		if table.Value(i, bestCol) > table.Value(top, bestCol) {
			top = i
		}
	}
	t.Set("tallest", table.Value(top, bestCol))

	var stack []int
	k := top
	for k != -1 {
		for c := 0; c < 4; c++ {
			table.Mark(k, c, "path")
		}
		stack = append(stack, k)
		k = below[k]
	}
	slices.Reverse(stack)
	return stack
}

// draw draws the stack from the side: each box as a rectangle as wide as its base, centred.
func draw(table *algoviz.Grid, names []string, stack []int, t *algoviz.Tracer) {
	reach := table.Value(stack[0], widthCol)/2 + 1 // the bottom box is the widest
	tallest := table.Value(stack[len(stack)-1], bestCol)
	plane := t.Plane("stack", algoviz.MustParseJSON("{\"x_min\": "+strconv.Itoa(-reach)+", \"x_max\": "+
		strconv.Itoa(reach)+", \"y_min\": 0, \"y_max\": "+strconv.Itoa(tallest)+
		", \"x_label\": \"width\", \"y_label\": \"height\"}"))
	floor := 0
	for _, k := range stack {
		half := float64(table.Value(k, widthCol)) / 2.0
		top := floor + table.Value(k, heightCol)
		plane.Path(names[k], [][2]float64{{-half, float64(floor)}, {half, float64(floor)},
			{half, float64(top)}, {-half, float64(top)}}, true, "path")
		floor = top
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	found := rotations(input.Get("boxes"))
	var names []string
	var spec strings.Builder
	spec.WriteString("{\"values\": [")
	for i, r := range found {
		names = append(names, r.name)
		if i > 0 {
			spec.WriteString(", ")
		}
		spec.WriteString("[" + strconv.Itoa(r.height) + ", " + strconv.Itoa(r.width) + ", " +
			strconv.Itoa(r.depth) + ", null]")
	}
	spec.WriteString("], \"row_labels\": [")
	for i, name := range names {
		if i > 0 {
			spec.WriteString(", ")
		}
		spec.WriteString("\"" + name + "\"")
	}
	spec.WriteString("], \"col_labels\": [\"height\", \"width\", \"depth\", \"tallest stack\"]}")
	table := t.Grid("boxes", algoviz.MustParseJSON(spec.String()))
	stack := solve(table, t)
	draw(table, names, stack, t)
}
