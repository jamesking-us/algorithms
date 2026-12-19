// Greedy best-first search on a grid: always expand the cell that looks closest to the goal.
package greedybestfirstsearch

import (
	"slices"

	"algoviz"
)

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// manhattan returns the number of steps from a to b if there were no walls.
func manhattan(grid *algoviz.Grid, a, b int) int {
	return abs(grid.Row(a)-grid.Row(b)) + abs(grid.Col(a)-grid.Col(b))
}

// findPath returns the cells of a path from start to goal, not always a shortest one, or an empty
// list if there is none.
func findPath(grid *algoviz.Grid, t *algoviz.Tracer, start, goal int) []int {
	parent := make([]int, grid.Size())
	for i := range parent {
		parent[i] = -1
	}
	discovered := make([]bool, grid.Size())
	openSet := t.PriorityQueue("open", "grid")

	grid.MarkCell(goal, "target")
	discovered[start] = true
	grid.SetCell(start, manhattan(grid, start, goal))
	grid.MarkCell(start, "frontier")
	openSet.Push(start, float64(manhattan(grid, start, goal)))

	reached := false
	for !openSet.Empty() {
		u := openSet.Pop()
		grid.MarkCell(u, "active")
		if u == goal {
			reached = true
			break
		}
		for v := range grid.Neighbors(u) {
			if !discovered[v] {
				discovered[v] = true
				parent[v] = u // the first way in is kept, however long it was
				estimate := manhattan(grid, v, goal)
				grid.SetCell(v, estimate)
				grid.MarkCell(v, "frontier")
				openSet.Push(v, float64(estimate))
			}
		}
		grid.MarkCell(u, "visited")
	}

	var path []int
	if reached {
		cell := goal
		for cell != -1 {
			path = append(path, cell)
			grid.MarkCell(cell, "path")
			cell = parent[cell]
		}
		slices.Reverse(path)
		t.Set("steps", len(path)-1)
	} else {
		t.Note("The open set is empty: there is no route to the goal")
	}
	return path
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	grid := t.Grid("grid", input.Get("grid"))
	start := input.Get("start")
	goal := input.Get("goal")
	findPath(grid, t, grid.Cell(start.At(0).Int(), start.At(1).Int()),
		grid.Cell(goal.At(0).Int(), goal.At(1).Int()))
}
