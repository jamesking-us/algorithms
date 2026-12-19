// Theta*: A* on a grid whose paths may run at any angle, because a cell may take its parent's parent as its own when it can see it.
package thetastar

import (
	"slices"
	"strconv"

	"algoviz"
)

// steps: the four straight steps, then the diagonals.
var steps = [][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {-1, 1}, {1, 1}, {1, -1}, {-1, -1}}

// squareRoot is the square root by Newton's iteration.
//
// Lengths along a line at any angle need real square roots. Newton's iteration is written out, with a fixed
// number of steps, so that all four languages of this site compute exactly the same numbers. In your own code,
// call the library's sqrt.
func squareRoot(value float64) float64 {
	if value <= 0.0 {
		return 0.0
	}
	root := (value + 1.0) / 2.0 // never below the true root
	for i := 0; i < 40; i++ {
		root = (root + value/root) / 2.0
	}
	return root
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// distance is the straight-line distance between the centres of two cells.
func distance(grid *algoviz.Grid, a, b int) float64 {
	dr := grid.Row(a) - grid.Row(b)
	dc := grid.Col(a) - grid.Col(b)
	return squareRoot(float64(dr*dr + dc*dc))
}

func isOpen(grid *algoviz.Grid, r, c int) bool {
	return r >= 0 && r < grid.Rows() && c >= 0 && c < grid.Cols() && !grid.IsWall(r, c)
}

// canStep: a step to one of the eight neighbours. A diagonal step may not cut a corner: both cells
// beside it must be open.
func canStep(grid *algoviz.Grid, r, c, dr, dc int) bool {
	return isOpen(grid, r+dr, c+dc) && isOpen(grid, r+dr, c) && isOpen(grid, r, c+dc)
}

// lineCells is the cells that the straight segment from the centre of a to the centre of b passes
// through, after a.
//
// Only whole numbers are used. errorTerm says which grid line the segment crosses next: a line between
// columns if it is positive, a line between rows if it is negative, and a corner of four cells if it
// is zero. At a corner the segment also touches the two cells beside it; with corners they are included.
func lineCells(grid *algoviz.Grid, a, b int, corners bool) []int {
	r, c := grid.Row(a), grid.Col(a)
	rEnd, cEnd := grid.Row(b), grid.Col(b)
	rows, cols := abs(rEnd-r), abs(cEnd-c)
	stepR := -1
	if rEnd > r {
		stepR = 1
	}
	stepC := -1
	if cEnd > c {
		stepC = 1
	}
	errorTerm := cols - rows
	var cells []int
	for r != rEnd || c != cEnd {
		if errorTerm > 0 {
			c += stepC
			errorTerm -= 2 * rows
		} else if errorTerm < 0 {
			r += stepR
			errorTerm += 2 * cols
		} else {
			if corners {
				cells = append(cells, grid.Cell(r, c+stepC))
				cells = append(cells, grid.Cell(r+stepR, c))
			}
			r += stepR
			c += stepC
			errorTerm += 2*cols - 2*rows
		}
		cells = append(cells, grid.Cell(r, c))
	}
	return cells
}

// lineOfSight is whether the segment between the centres of a and b touches no wall.
func lineOfSight(grid *algoviz.Grid, a, b int) bool {
	for _, cell := range lineCells(grid, a, b, true) {
		if grid.IsWall(grid.Row(cell), grid.Col(cell)) {
			return false
		}
	}
	return true
}

func pair(r, c int) string {
	return "(" + strconv.Itoa(r) + ", " + strconv.Itoa(c) + ")"
}

// thetaStar returns the turning points of a short any-angle path from start to goal, or an empty
// list if there is none.
func thetaStar(grid *algoviz.Grid, t *algoviz.Tracer, start, goal int) []int {
	cost := make([]float64, grid.Size())
	parent := make([]int, grid.Size())
	for i := range parent {
		parent[i] = -1
	}
	done := make([]bool, grid.Size())
	openSet := t.PriorityQueue("open", "grid")
	explained := false
	expanded := 0

	grid.MarkCell(goal, "target")
	parent[start] = start
	grid.SetReal(grid.Row(start), grid.Col(start), 0.0)
	grid.MarkCell(start, "frontier")
	openSet.Push(start, distance(grid, start, goal))

	for !openSet.Empty() {
		u := openSet.Pop()
		if done[u] {
			continue // a stale entry: u was expanded earlier at a lower cost
		}
		done[u] = true
		expanded++
		t.Set("expanded", expanded)
		grid.MarkCell(u, "active")
		if u == goal {
			break
		}
		r, c := grid.Row(u), grid.Col(u)
		for _, step := range steps {
			dr, dc := step[0], step[1]
			if !canStep(grid, r, c, dr, dc) {
				continue
			}
			v := grid.Cell(r+dr, c+dc)
			if done[v] {
				continue
			}
			p := parent[u]
			var via int
			var candidate float64
			if lineOfSight(grid, p, v) {
				via = p // straight from u's parent, skipping u
				candidate = cost[p] + distance(grid, p, v)
			} else {
				via = u // one step from u, as in A*
				candidate = cost[u] + distance(grid, u, v)
			}
			if parent[v] == -1 || candidate < cost[v] {
				cost[v] = candidate
				parent[v] = via
				grid.SetReal(r+dr, c+dc, candidate)
				grid.MarkCell(v, "frontier")
				openSet.Push(v, candidate+distance(grid, v, goal))
				if via != u && !explained {
					explained = true
					t.Note(pair(r+dr, c+dc) + " can see " + pair(grid.Row(via), grid.Col(via)) +
						", the parent of " + pair(r, c) + ": its cost is measured along the straight line from there")
				}
			}
		}
		grid.MarkCell(u, "visited")
	}

	if !done[goal] {
		t.Note("The open set is empty: there is no route to the goal")
		return nil
	}
	points := []int{goal}
	for points[len(points)-1] != start {
		points = append(points, parent[points[len(points)-1]])
	}
	slices.Reverse(points)
	for k := 1; k < len(points); k++ {
		for _, cell := range lineCells(grid, points[k-1], points[k], false) {
			grid.MarkCell(cell, "path")
		}
	}
	for _, point := range points {
		grid.MarkCell(point, "pivot")
	}
	t.Set("Theta* length", cost[goal])
	return points
}

// aStar is plain A* with the same eight steps and the same estimate. Returns its path, its length
// and how many cells it expanded.
func aStar(grid *algoviz.Grid, t *algoviz.Tracer, start, goal int) ([]int, float64, int) {
	cost := make([]float64, grid.Size())
	parent := make([]int, grid.Size())
	for i := range parent {
		parent[i] = -1
	}
	done := make([]bool, grid.Size())
	queue := t.PriorityQueue("a-star queue")
	parent[start] = start
	queue.Push(start, distance(grid, start, goal))
	expanded := 0
	for !queue.Empty() {
		u := queue.Pop()
		if done[u] {
			continue
		}
		done[u] = true
		expanded++
		if u == goal {
			break
		}
		r, c := grid.Row(u), grid.Col(u)
		for _, step := range steps {
			if canStep(grid, r, c, step[0], step[1]) {
				v := grid.Cell(r+step[0], c+step[1])
				candidate := cost[u] + distance(grid, u, v)
				if parent[v] == -1 || candidate < cost[v] {
					cost[v] = candidate
					parent[v] = u
					queue.Push(v, candidate+distance(grid, v, goal))
				}
			}
		}
	}
	if !done[goal] {
		return nil, 0.0, expanded
	}
	path := []int{goal}
	for path[len(path)-1] != start {
		path = append(path, parent[path[len(path)-1]])
	}
	slices.Reverse(path)
	return path, cost[goal], expanded
}

// compare runs A* without recording it, and draws its path on a second copy of the map.
func compare(grid, aStarGrid *algoviz.Grid, t *algoviz.Tracer, start, goal int) {
	t.Pause()
	path, length, expanded := aStar(grid, t, start, goal)
	t.Resume()
	aStarGrid.MarkCell(goal, "target")
	for _, cell := range path {
		aStarGrid.MarkCell(cell, "path")
	}
	t.Set("A* length", length)
	t.Note("A* with the same eight steps can only turn at 45 or 90 degrees. It expanded " + strconv.Itoa(expanded) + " cells")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Turning point")
	grid := t.Grid("map", input.Get("grid"))
	s := input.Get("start")
	g := input.Get("goal")
	start := grid.Cell(s.At(0).Int(), s.At(1).Int())
	goal := grid.Cell(g.At(0).Int(), g.At(1).Int())
	if len(thetaStar(grid, t, start, goal)) > 0 {
		compare(grid, t.Grid("a-star", input.Get("grid")), t, start, goal)
	}
}
