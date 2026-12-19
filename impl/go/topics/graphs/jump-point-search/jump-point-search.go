// Jump point search: A* on a uniform grid that skips over the cells where every best path looks
// the same.
package jumppointsearch

import (
	"slices"
	"strconv"

	"algoviz"
)

const straight = 10 // the cost of one step
const diagonal = 14 // close to 10·√2

// compass holds the four straight steps, then the diagonals.
var compass = [][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {-1, 1}, {1, 1}, {1, -1}, {-1, -1}}

// search is one search on one grid, with the cells it has shown so far.
type search struct {
	grid      *algoviz.Grid
	t         *algoviz.Tracer
	goal      int
	shown     []bool  // cells that already have a colour: scanned, queued or the goal
	explained [2]bool // whether a straight and a diagonal jump point have been explained yet
	scanned   int     // how many cells the scans have passed over
	expanded  int     // how many cells have been taken off the queue and expanded
}

func newSearch(grid *algoviz.Grid, t *algoviz.Tracer, goal int) *search {
	s := &search{grid: grid, t: t, goal: goal, shown: make([]bool, grid.Size())}
	s.shown[goal] = true
	return s
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

func signum(x int) int {
	if x > 0 {
		return 1
	}
	if x < 0 {
		return -1
	}
	return 0
}

func compassName(dr, dc int) string {
	vertical := []string{"north", "", "south"}[dr+1]
	horizontal := []string{"west", "", "east"}[dc+1]
	if vertical != "" && horizontal != "" {
		return vertical + "-" + horizontal
	}
	return vertical + horizontal
}

// octile returns the cost from a to b if there were no walls: diagonal steps while both
// coordinates differ, straight ones after.
func octile(grid *algoviz.Grid, a, b int) int {
	rows := abs(grid.Row(a) - grid.Row(b))
	cols := abs(grid.Col(a) - grid.Col(b))
	return straight*max(rows, cols) + (diagonal-straight)*min(rows, cols)
}

func isOpen(grid *algoviz.Grid, r, c int) bool {
	return 0 <= r && r < grid.Rows() && 0 <= c && c < grid.Cols() && !grid.IsWall(r, c)
}

// canStep reports whether a step from (r, c) in direction (dr, dc) is allowed. A diagonal step may
// not cut a corner: both cells it passes between must be open.
func canStep(grid *algoviz.Grid, r, c, dr, dc int) bool {
	return isOpen(grid, r+dr, c+dc) && isOpen(grid, r+dr, c) && isOpen(grid, r, c+dc)
}

// forced reports, after a straight step (dr, dc) into (r, c), whether the cell beside it, on the
// given side (1 or -1), must be reached through here. It must if it is open and the cell behind it
// is a wall: then nothing could step to it diagonally from the cell we came from.
func forced(grid *algoviz.Grid, r, c, dr, dc, side int) bool {
	besideR := r + side*dc
	besideC := c + side*dr
	return isOpen(grid, besideR, besideC) && !isOpen(grid, besideR-dr, besideC-dc)
}

// search returns the cells of a cheapest path from start to the goal, or an empty list if there is
// none.
func (s *search) search(start int) []int {
	grid := s.grid
	t := s.t
	cost := make([]int, grid.Size())
	parent := make([]int, grid.Size())
	for i := range cost {
		cost[i] = -1
		parent[i] = -1
	}
	done := make([]bool, grid.Size())
	openSet := t.PriorityQueue("open", "grid")

	grid.MarkCell(s.goal, "target")
	cost[start] = 0
	s.shown[start] = true
	grid.SetCell(start, 0)
	grid.MarkCell(start, "frontier")
	openSet.Push(start, float64(octile(grid, start, s.goal)))

	for !openSet.Empty() {
		u := openSet.Pop()
		if done[u] {
			continue // a stale entry: u was expanded earlier at a lower cost
		}
		done[u] = true
		s.expanded++
		t.Set("expanded", s.expanded)
		grid.MarkCell(u, "active")
		if u == s.goal {
			break
		}
		for _, d := range s.directions(u, parent[u]) {
			dr := d[0]
			dc := d[1]
			t.Set("scan", compassName(dr, dc))
			v := s.jump(grid.Row(u), grid.Col(u), dr, dc)
			if v == -1 || done[v] {
				continue
			}
			s.explain(v, dr, dc)
			candidate := cost[u] + octile(grid, u, v)
			if cost[v] == -1 || candidate < cost[v] {
				cost[v] = candidate
				parent[v] = u
				s.shown[v] = true
				grid.SetCell(v, candidate)
				grid.MarkCell(v, "frontier")
				openSet.Push(v, float64(candidate+octile(grid, v, s.goal)))
			}
		}
		grid.MarkCell(u, "done")
	}

	if !done[s.goal] {
		t.Note("The open set is empty: there is no route to the goal")
		return nil
	}
	t.Set("path cost", cost[s.goal])
	return s.markPath(parent)
}

// jump scans from (r, c) in direction (dr, dc) and returns the first jump point, or -1 if the scan
// ends at a wall. A jump point is the goal, a cell with a forced neighbour, or a cell on a
// diagonal from which a straight scan finds one of those.
func (s *search) jump(r, c, dr, dc int) int {
	grid := s.grid
	for canStep(grid, r, c, dr, dc) {
		r += dr
		c += dc
		cell := grid.Cell(r, c)
		if cell == s.goal {
			return cell
		}
		if dr == 0 || dc == 0 {
			if forced(grid, r, c, dr, dc, 1) || forced(grid, r, c, dr, dc, -1) {
				return cell
			}
		} else if s.jump(r, c, dr, 0) != -1 {
			return cell
		} else if s.jump(r, c, 0, dc) != -1 {
			return cell
		}
		s.passOver(cell)
	}
	return -1
}

// passOver shows that a scan went through a cell without stopping: it never enters the queue from
// this direction.
func (s *search) passOver(cell int) {
	if !s.shown[cell] {
		s.shown[cell] = true
		s.scanned++
		s.grid.MarkCell(cell, "visited")
	}
}

// directions returns the directions worth scanning from a cell, given the jump point it was
// reached from. Every other direction leads to cells that are reached at least as cheaply without
// passing through this cell.
func (s *search) directions(cell, parent int) [][2]int {
	grid := s.grid
	if parent == -1 {
		return compass
	}
	r := grid.Row(cell)
	c := grid.Col(cell)
	dr := signum(r - grid.Row(parent))
	dc := signum(c - grid.Col(parent))
	if dr != 0 && dc != 0 {
		return [][2]int{{dr, 0}, {0, dc}, {dr, dc}}
	}
	result := [][2]int{{dr, dc}}
	for _, side := range []int{1, -1} {
		if forced(grid, r, c, dr, dc, side) {
			result = append(result, [2]int{side * dc, side * dr}, [2]int{dr + side*dc, dc + side*dr})
		}
	}
	return result
}

// explain says why a scan stopped at v, the first time a straight scan stops and the first time a
// diagonal one does.
func (s *search) explain(v, dr, dc int) {
	kind := 1
	if dr == 0 || dc == 0 {
		kind = 0
	}
	if v == s.goal || s.explained[kind] {
		return
	}
	s.explained[kind] = true
	where := "(" + strconv.Itoa(s.grid.Row(v)) + ", " + strconv.Itoa(s.grid.Col(v)) + ")"
	if kind == 0 {
		s.t.Note("The scan stops at " + where + ": a wall hides the cell beside it from the cells behind, " +
			"so a best path to that cell may have to turn here")
	} else {
		s.t.Note("The diagonal scan stops at " + where + ": a straight scan from it reaches the goal or a cell " +
			"where a path may turn, so a best path may leave the diagonal here")
	}
}

// markPath walks back from the goal through the jump points, filling in the cells between them.
func (s *search) markPath(parent []int) []int {
	grid := s.grid
	path := []int{s.goal}
	cell := s.goal
	for parent[cell] != -1 {
		previous := parent[cell]
		r := grid.Row(cell)
		c := grid.Col(cell)
		dr := signum(grid.Row(previous) - r)
		dc := signum(grid.Col(previous) - c)
		for cell != previous {
			r += dr
			c += dc
			cell = grid.Cell(r, c)
			path = append(path, cell)
		}
	}
	slices.Reverse(path)
	for _, step := range path {
		grid.MarkCell(step, "path")
	}
	return path
}

// aStarExpansions returns how many cells plain A* takes off its queue on the same map, with the
// same costs and the same estimate. It uses one of the tracer's queues so that ties are broken
// the same way in every language.
func aStarExpansions(grid *algoviz.Grid, t *algoviz.Tracer, start, goal int) int {
	cost := make([]int, grid.Size())
	for i := range cost {
		cost[i] = -1
	}
	done := make([]bool, grid.Size())
	queue := t.PriorityQueue("a-star")
	cost[start] = 0
	queue.Push(start, float64(octile(grid, start, goal)))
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
		r := grid.Row(u)
		c := grid.Col(u)
		for _, d := range compass {
			if canStep(grid, r, c, d[0], d[1]) {
				v := grid.Cell(r+d[0], c+d[1])
				step := diagonal
				if d[0] == 0 || d[1] == 0 {
					step = straight
				}
				candidate := cost[u] + step
				if cost[v] == -1 || candidate < cost[v] {
					cost[v] = candidate
					queue.Push(v, float64(candidate+octile(grid, v, goal)))
				}
			}
		}
	}
	return expanded
}

// findPath returns the cells of a cheapest path from start to goal, or an empty list if there is
// none. Steps go to any of the eight neighbours; a diagonal step may not cut a corner.
func findPath(grid *algoviz.Grid, t *algoviz.Tracer, start, goal int) []int {
	s := newSearch(grid, t, goal)
	path := s.search(start)
	t.Pause() // the comparison is not part of the search: run it without recording
	plain := aStarExpansions(grid, t, start, goal)
	t.Resume()
	t.Note("Jump point search took " + strconv.Itoa(s.expanded) + " cells off its queue and scanned " +
		strconv.Itoa(s.scanned) + ". A* on the same map takes " + strconv.Itoa(plain) + " cells off its queue")
	return path
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	grid := t.Grid("grid", input.Get("grid"))
	start := input.Get("start")
	goal := input.Get("goal")
	findPath(grid, t, grid.Cell(start.At(0).Int(), start.At(1).Int()),
		grid.Cell(goal.At(0).Int(), goal.At(1).Int()))
}
