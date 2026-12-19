// Dancing links: Knuth's Algorithm X for exact cover, on a sparse table of doubly linked nodes.
//
// Each 1 in the table is a node linked to its neighbours left, right, up and down. Covering an item
// unlinks the options that contain it; uncovering puts the same nodes back in reverse order, which
// works because a removed node still remembers its neighbours.
package dancinglinks

import (
	"slices"
	"strings"

	"algoviz"
)

// links finds every set of options (rows) that together contain each item (column) exactly once.
//
// Node 0 is the root, nodes 1..m head the item columns, and the rest are the 1s of the table.
// The sizes table above the options shows how many options are still linked into each column.
type links struct {
	options   *algoviz.Grid
	sizes     *algoviz.Grid
	t         *algoviz.Tracer
	names     []string // what each option is called
	left      []int
	right     []int
	up        []int
	down      []int
	column    []int // the header of the node's column
	row       []int // the option the node belongs to (-1 for the root and headers)
	size      []int // how many options are still linked into each column
	chosen    []int // the options picked so far
	solutions [][]int
}

func newLinks(options, sizes *algoviz.Grid, t *algoviz.Tracer, names []string) *links {
	d := &links{options: options, sizes: sizes, t: t, names: names}
	items := options.Cols()
	d.size = make([]int, items+1)
	for c := 0; c <= items; c++ {
		// The root and the headers form one circular row; each header starts as an empty column.
		d.addNode(c, -1)
		if c > 0 {
			d.left[c] = c - 1
		} else {
			d.left[c] = items
		}
		if c < items {
			d.right[c] = c + 1
		} else {
			d.right[c] = 0
		}
	}
	for r := 0; r < options.Rows(); r++ {
		first := -1 // the option's first node
		for item := 0; item < items; item++ {
			if options.Value(r, item) == 0 {
				continue
			}
			c := item + 1
			node := d.addNode(c, r)
			if first < 0 {
				first = node
			} else {
				// Append the node at the end of its option's circular row ...
				d.left[node] = d.left[first]
				d.right[node] = first
				d.right[d.left[first]] = node
				d.left[first] = node
			}
			// ... and at the bottom of its column.
			d.up[node] = d.up[c]
			d.down[node] = c
			d.down[d.up[c]] = node
			d.up[c] = node
			d.size[c]++
		}
	}
	for c := 1; c <= items; c++ {
		sizes.Set(0, c-1, d.size[c])
	}
	return d
}

// addNode makes a new node in this column and option, linked only to itself in all four directions.
func (d *links) addNode(col, option int) int {
	node := len(d.left)
	d.left = append(d.left, node)
	d.right = append(d.right, node)
	d.up = append(d.up, node)
	d.down = append(d.down, node)
	d.column = append(d.column, col)
	d.row = append(d.row, option)
	return node
}

// unlink takes node j out of its column. It keeps its own up and down links.
func (d *links) unlink(j int) {
	d.down[d.up[j]] = d.down[j]
	d.up[d.down[j]] = d.up[j]
	c := d.column[j]
	d.size[c]--
	d.options.Mark(d.row[j], c-1, "rejected")
	d.sizes.Set(0, c-1, d.size[c])
}

// relink puts node j back where it was, using the links it kept.
func (d *links) relink(j int) {
	c := d.column[j]
	d.size[c]++
	d.sizes.Set(0, c-1, d.size[c])
	d.options.Mark(d.row[j], c-1, "idle")
	d.down[d.up[j]] = j
	d.up[d.down[j]] = j
}

// cover removes column c from the header row, and every option that contains c from the other columns.
func (d *links) cover(c int) {
	d.sizes.Mark(0, c-1, "rejected")
	d.right[d.left[c]] = d.right[c]
	d.left[d.right[c]] = d.left[c]
	for i := d.down[c]; i != c; i = d.down[i] {
		d.options.Mark(d.row[i], c-1, "rejected")
		for j := d.right[i]; j != i; j = d.right[j] {
			d.unlink(j)
		}
	}
}

// uncover undoes cover(c), visiting the nodes in exactly the opposite order.
func (d *links) uncover(c int) {
	for i := d.up[c]; i != c; i = d.up[i] {
		for j := d.left[i]; j != i; j = d.left[j] {
			d.relink(j)
		}
		d.options.Mark(d.row[i], c-1, "idle")
	}
	d.right[d.left[c]] = c
	d.left[d.right[c]] = c
	d.sizes.Mark(0, c-1, "idle")
}

// markOption marks every cell of the option that node r belongs to.
func (d *links) markOption(r int, state string) {
	j := r
	for {
		d.options.Mark(d.row[j], d.column[j]-1, state)
		j = d.right[j]
		if j == r {
			break
		}
	}
}

// search is Algorithm X: cover the item with the fewest options left, then try each of those
// options in turn.
func (d *links) search() {
	t := d.t
	t.Enter("search", "depth", len(d.chosen))
	if d.right[0] == 0 {
		// Every item is covered: the chosen options are an exact cover.
		cover := slices.Clone(d.chosen)
		slices.Sort(cover)
		d.solutions = append(d.solutions, cover)
		t.Set("solutions", len(d.solutions))
		var labels []string
		for _, r := range cover {
			labels = append(labels, d.names[r])
		}
		t.Set("cover", strings.Join(labels, ", "))
		t.Exit()
		return
	}
	// Choose the column with the fewest options left: the leftmost of them on a tie.
	best := 0
	fewest := 0
	for c := d.right[0]; c != 0; c = d.right[c] {
		count := d.sizes.Get(0, c-1)
		if best == 0 || count < fewest {
			best = c
			fewest = count
		}
	}
	if fewest == 0 {
		// No option left contains this item, so nothing below here can cover it.
		d.sizes.Mark(0, best-1, "active")
		d.sizes.Mark(0, best-1, "idle")
		t.Exit()
		return
	}
	d.cover(best)
	for r := d.down[best]; r != best; r = d.down[r] {
		d.chosen = append(d.chosen, d.row[r])
		d.markOption(r, "path")
		for j := d.right[r]; j != r; j = d.right[j] {
			d.cover(d.column[j])
		}
		d.search()
		for j := d.left[r]; j != r; j = d.left[j] {
			d.uncover(d.column[j])
		}
		d.markOption(r, "rejected") // still out of play while column best is covered
		d.chosen = d.chosen[:len(d.chosen)-1]
	}
	d.uncover(best)
	t.Exit()
}

// exactCovers returns every exact cover of the options table, each as a sorted list of row numbers.
func exactCovers(t *algoviz.Tracer, options, sizes *algoviz.Grid, names []string) [][]int {
	d := newLinks(options, sizes, t, names)
	d.search()
	if len(d.solutions) == 0 {
		t.Note("Every branch ended at an item that no option left could cover: there is no exact cover")
	}
	return d.solutions
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	spec := input.Get("options")
	items := spec.Get("col_labels").Strs()
	names := spec.Get("row_labels").Strs()
	sizes := t.Table("sizes", []string{"size"}, items)
	options := t.Grid("options", spec)
	t.Legend("path", "Chosen")
	t.Legend("rejected", "Covered")
	t.Legend("active", "No option left")
	exactCovers(t, options, sizes, names)
}
