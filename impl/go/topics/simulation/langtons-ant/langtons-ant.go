// Langton's ant: on a white cell turn right, on a black cell turn left; flip the cell and step forward.
//
// Two rules and a board of white cells give a hundred steps of tidy patterns, ten thousand steps
// of apparent chaos, and then a "highway" that the ant builds for ever, repeating every 104 steps.
package langtonsant

import (
	"slices"
	"strconv"

	"algoviz"
)

var headings = []string{"up", "right", "down", "left"}

var dr = []int{-1, 0, 1, 0} // a step in each heading, in the same order
var dc = []int{0, 1, 0, -1}

func colour(black bool) string {
	if black {
		return "done"
	}
	return "idle"
}

// catchUp redraws, after steps that were not shown, the cells that changed and the ant. Returns
// where the ant is drawn.
func catchUp(board *algoviz.Grid, t *algoviz.Tracer, black, shown []bool, shownAnt, ant, heading, step int) int {
	for cell := 0; cell < board.Size(); cell++ {
		if cell != ant && (black[cell] != shown[cell] || cell == shownAnt) {
			board.MarkCell(cell, colour(black[cell]))
			shown[cell] = black[cell]
		}
	}
	if ant >= 0 {
		board.MarkCell(ant, "active")
		t.Set("heading", headings[heading])
	}
	t.Set("step", step)
	return ant
}

// langtonsAnt moves the ant steps times, or until it walks off the board. Returns the number of
// steps taken. The first detailedSteps steps are shown one by one; after that the board is shown
// every showEvery steps.
func langtonsAnt(board *algoviz.Grid, t *algoviz.Tracer, black []bool, r, c, heading, steps, detailedSteps, showEvery int) int {
	rows := board.Rows()
	cols := board.Cols()
	board.Mark(r, c, "active")
	t.Set("heading", headings[heading])
	shown := slices.Clone(black) // what is on screen, which lags behind while recording is paused
	shownAnt := -1
	paused := false
	step := 0
	for step < steps {
		if step == detailedSteps {
			t.Note("Skipping ahead: from here on the board is shown every " + strconv.Itoa(showEvery) + " steps.")
			t.Pause()
			paused = true
			shown = slices.Clone(black)
			shownAnt = board.Cell(r, c)
		}
		cell := board.Cell(r, c)
		if black[cell] {
			heading = (heading + 3) % 4 // on black, turn left
		} else {
			heading = (heading + 1) % 4 // on white, turn right
		}
		black[cell] = !black[cell] // flip the cell
		board.Mark(r, c, colour(black[cell]))
		r += dr[heading] // and step forward
		c += dc[heading]
		step++
		if r < 0 || r >= rows || c < 0 || c >= cols {
			break
		}
		board.Mark(r, c, "active")
		t.Set("heading", headings[heading])
		t.Set("step", step)
		if paused && step%showEvery == 0 && step < steps {
			t.Resume()
			shownAnt = catchUp(board, t, black, shown, shownAnt, board.Cell(r, c), heading, step)
			t.Pause()
		}
	}
	onBoard := r >= 0 && r < rows && c >= 0 && c < cols
	if paused {
		t.Resume()
		ant := -1
		if onBoard {
			ant = board.Cell(r, c)
		}
		catchUp(board, t, black, shown, shownAnt, ant, heading, step)
	} else if !onBoard {
		t.Set("step", step)
	}
	if !onBoard {
		t.Note("The ant has walked off the board after " + strconv.Itoa(step) + " steps.")
	}
	return step
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	board := t.Grid("board", input.Get("board"))
	black := make([]bool, board.Size())
	lines := input.Get("board").Get("cells").Items()
	for r := 0; r < len(lines); r++ {
		line := lines[r].Str()
		for c := 0; c < len(line); c++ {
			black[r*len(line)+c] = line[c] == 'B'
		}
	}
	for cell := 0; cell < board.Size(); cell++ {
		if black[cell] {
			board.MarkCell(cell, "done")
		}
	}
	ant := input.Get("ant")
	langtonsAnt(board, t, black, ant.At(0).Int(), ant.At(1).Int(), slices.Index(headings, input.Get("heading").Str()),
		input.Get("steps").Int(), input.Get("detailed_steps").Int(), input.Get("show_every").Int())
}
