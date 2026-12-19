// Flood fill: paint every cell that can be reached from a start cell, by recursion.
package floodfill

import "algoviz"

// paint returns the cells reachable from start, in the order they were painted.
func paint(grid *algoviz.Grid, t *algoviz.Tracer, start int) []int {
	painted := make([]bool, grid.Size())
	var order []int
	fill(grid, t, start, 1, painted, &order)
	t.Set("painted", len(order))
	return order
}

// fill paints this cell, then every unpainted cell that can be reached through it.
func fill(grid *algoviz.Grid, t *algoviz.Tracer, cell, depth int, painted []bool, order *[]int) {
	t.Enter("fill", "r", grid.Row(cell), "c", grid.Col(cell))
	painted[cell] = true
	*order = append(*order, cell)
	grid.SetCell(cell, depth) // how many calls are open, this one included
	grid.MarkCell(cell, "active")
	for neighbor := range grid.Neighbors(cell) {
		if !painted[neighbor] {
			fill(grid, t, neighbor, depth+1, painted, order)
		}
	}
	grid.MarkCell(cell, "done")
	t.Exit()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	grid := t.Grid("grid", input.Get("grid"))
	start := input.Get("start")
	paint(grid, t, grid.Cell(start.At(0).Int(), start.At(1).Int()))
}
