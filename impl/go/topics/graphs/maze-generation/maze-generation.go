// Maze generation: carve a perfect maze out of solid rock, by random depth-first search or by
// Prim's algorithm.
//
// Rooms are the cells on odd rows and odd columns. The cell between two neighbouring rooms is the
// wall that separates them, and carving it joins the two rooms. Every other cell stays rock.
package mazegeneration

import "algoviz"

// roomsNextTo returns the rooms above, right of, below and left of this one: two cells away,
// inside the border.
func roomsNextTo(maze *algoviz.Grid, room int) []int {
	r := maze.Row(room)
	c := maze.Col(room)
	steps := [][2]int{{r - 2, c}, {r, c + 2}, {r + 2, c}, {r, c - 2}}
	var rooms []int
	for _, step := range steps {
		if 0 < step[0] && step[0] < maze.Rows()-1 && 0 < step[1] && step[1] < maze.Cols()-1 {
			rooms = append(rooms, maze.Cell(step[0], step[1]))
		}
	}
	return rooms
}

// wallBetween returns the cell halfway between two neighbouring rooms.
func wallBetween(a, b int) int {
	return (a + b) / 2
}

// carveByBacktracking is random depth-first search: dig into a random unvisited neighbour; at a
// dead end, back up. It returns, for every cell, whether it has been carved open.
func carveByBacktracking(maze *algoviz.Grid, t *algoviz.Tracer, prng *algoviz.Prng) []bool {
	openCell := make([]bool, maze.Size())
	stack := t.Stack("stack", "maze")
	start := maze.Cell(1, 1)
	openCell[start] = true
	maze.MarkCell(start, "frontier")
	stack.Push(start)

	for !stack.Empty() {
		room := stack.Top()
		var unvisited []int
		for _, other := range roomsNextTo(maze, room) {
			if !openCell[other] {
				unvisited = append(unvisited, other)
			}
		}
		if len(unvisited) > 0 {
			other := unvisited[prng.NextInt(len(unvisited))]
			wall := wallBetween(room, other)
			openCell[wall] = true
			maze.MarkCell(wall, "frontier")
			openCell[other] = true
			maze.MarkCell(other, "frontier")
			stack.Push(other)
		} else {
			stack.Pop() // a dead end: nothing new to reach from here
			maze.MarkCell(room, "visited")
			if !stack.Empty() {
				maze.MarkCell(wallBetween(room, stack.Top()), "visited")
			}
		}
	}
	return openCell
}

// candidate is a wall on the edge of the maze, and the room behind it.
type candidate struct {
	wall int
	room int
}

// addRoom is Prim's step: take a room into the maze, and note each wall that now separates the
// maze from rock.
func addRoom(maze *algoviz.Grid, room int, openCell []bool, candidates *[]candidate) {
	openCell[room] = true
	maze.MarkCell(room, "visited")
	for _, other := range roomsNextTo(maze, room) {
		if !openCell[other] {
			wall := wallBetween(room, other)
			maze.MarkCell(wall, "frontier")
			*candidates = append(*candidates, candidate{wall, other})
		}
	}
}

// carveByPrim is randomised Prim: keep every wall between the maze and the rock outside it, and
// open a random one. It returns, for every cell, whether it has been carved open.
func carveByPrim(maze *algoviz.Grid, prng *algoviz.Prng) []bool {
	openCell := make([]bool, maze.Size())
	var candidates []candidate // every wall on the edge of the maze

	addRoom(maze, maze.Cell(1, 1), openCell, &candidates)
	for len(candidates) > 0 {
		k := prng.NextInt(len(candidates))
		chosen := candidates[k]
		candidates[k] = candidates[len(candidates)-1] // remove entry k: move the last one into its place
		candidates = candidates[:len(candidates)-1]
		if openCell[chosen.room] {
			maze.MarkCell(chosen.wall, "rejected") // the room behind it has joined since: opening this would make a loop
		} else {
			openCell[chosen.wall] = true
			maze.MarkCell(chosen.wall, "visited")
			addRoom(maze, chosen.room, openCell, &candidates)
		}
	}
	return openCell
}

// countDeadEnds counts the rooms with exactly one way out.
func countDeadEnds(maze *algoviz.Grid, openCell []bool) int {
	deadEnds := 0
	for r := 1; r < maze.Rows()-1; r += 2 {
		for c := 1; c < maze.Cols()-1; c += 2 {
			walls := []int{maze.Cell(r-1, c), maze.Cell(r, c+1), maze.Cell(r+1, c), maze.Cell(r, c-1)}
			exits := 0
			for _, wall := range walls {
				if openCell[wall] {
					exits++
				}
			}
			if exits == 1 {
				deadEnds++
			}
		}
	}
	return deadEnds
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	maze := t.Grid("maze", input.Get("grid"))
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	var openCell []bool
	if input.Get("algorithm").Str() == "prim" {
		openCell = carveByPrim(maze, prng)
	} else {
		openCell = carveByBacktracking(maze, t, prng)
	}
	rooms := (maze.Rows() / 2) * (maze.Cols() / 2)
	opened := 0
	for _, open := range openCell {
		if open {
			opened++
		}
	}
	t.Set("rooms", rooms)
	t.Set("walls opened", opened-rooms)
	t.Set("dead ends", countDeadEnds(maze, openCell))
}
