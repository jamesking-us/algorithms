// A* search on a grid: Dijkstra's algorithm steered by an estimate of the distance to go.
package astar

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

// manhattan returns the number of steps from a to b if there were no walls: never an
// overestimate.
func manhattan(grid *algoviz.Grid, a, b int) int {
	return abs(grid.Row(a)-grid.Row(b)) + abs(grid.Col(a)-grid.Col(b))
}

// findPath returns the cells of a shortest path from start to goal, or an empty list if there is
// none.
func findPath(grid *algoviz.Grid, t *algoviz.Tracer, start, goal int) []int {
	unreached := grid.Size()
	cost := make([]int, grid.Size())
	parent := make([]int, grid.Size())
	for i := range cost {
		cost[i] = unreached
		parent[i] = -1
	}
	done := make([]bool, grid.Size())
	openSet := t.PriorityQueue("open", "grid")

	grid.MarkCell(goal, "target")
	cost[start] = 0
	grid.SetCell(start, 0)
	grid.MarkCell(start, "frontier")
	openSet.Push(start, float64(manhattan(grid, start, goal)))

	for !openSet.Empty() {
		u := openSet.Pop()
		if done[u] {
			continue // a stale entry: u was expanded earlier at a lower cost
		}
		done[u] = true
		grid.MarkCell(u, "active")
		if u == goal {
			break
		}
		for v := range grid.Neighbors(u) {
			candidate := cost[u] + 1
			if candidate < cost[v] {
				cost[v] = candidate
				parent[v] = u
				grid.SetCell(v, candidate)
				grid.MarkCell(v, "frontier")
				openSet.Push(v, float64(candidate+manhattan(grid, v, goal)))
			}
		}
		grid.MarkCell(u, "visited")
	}

	var path []int
	if done[goal] {
		cell := goal
		for cell != -1 {
			path = append(path, cell)
			grid.MarkCell(cell, "path")
			cell = parent[cell]
		}
		slices.Reverse(path)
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
