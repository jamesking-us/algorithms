package algoviz

import "iter"

// Grid is a rectangle of cells addressed by row and column: a map with walls, or a table of
// numbers with row and column labels. Cells hold integers (Get, Set) or real numbers (GetReal,
// SetReal). A cell can also be named by one number, r*cols + c.
type Grid struct {
	t            *Tracer
	id           string
	rows, cols   int
	labelledRows bool
	wall         []bool
	v            []int
	real         []float64
}

// Grid makes a grid from the standard input shape: a map {"cells": ["..#.", "...."]}, where #
// is a wall, or a table {"values": [[0, 1], [2, null]], "row_labels": [...], "col_labels": [...]}.
func (t *Tracer) Grid(id string, spec JSON) *Grid {
	return t.newGrid(id, spec.Get("cells"), spec.Get("values"), spec.Get("row_labels"), spec.Get("col_labels"))
}

// Table makes an empty table with one row and one column per label. Cells show nothing until
// they are set. A table may start with no rows and grow with AddRow.
func (t *Tracer) Table(id string, rowLabels, colLabels []string) *Grid {
	return t.newGrid(id, JSON{}, JSON{}, stringsJSON(rowLabels), stringsJSON(colLabels))
}

func stringsJSON(items []string) JSON {
	out := make([]JSON, len(items))
	for i, item := range items {
		out[i] = JSON{item}
	}
	return JSON{out}
}

func (t *Tracer) newGrid(id string, cells, values, rowLabels, colLabels JSON) *Grid {
	t.claim(id, "grid")
	g := &Grid{t: t, id: id, labelledRows: !rowLabels.IsNull()}
	switch {
	case !cells.IsNull():
		g.rows, g.cols = cells.Len(), len(cells.At(0).Str())
	case !values.IsNull():
		g.rows, g.cols = values.Len(), values.At(0).Len()
	default:
		g.rows, g.cols = rowLabels.Len(), colLabels.Len()
	}
	g.wall = make([]bool, g.rows*g.cols)
	g.v = make([]int, g.rows*g.cols)
	g.real = make([]float64, g.rows*g.cols)
	walls := [][]int{}
	for r := 0; r < g.rows; r++ {
		for c := 0; c < g.cols; c++ {
			if !cells.IsNull() && cells.At(r).Str()[c] == '#' {
				g.wall[g.Cell(r, c)] = true
				walls = append(walls, []int{r, c})
			}
			if !values.IsNull() && !values.At(r).At(c).IsNull() {
				g.v[g.Cell(r, c)] = values.At(r).At(c).Int()
				g.real[g.Cell(r, c)] = values.At(r).At(c).Float()
			}
		}
	}
	t.emit("grid.new", "id", id, "rows", g.rows, "cols", g.cols, "walls", walls, "values", values,
		"row_labels", rowLabels, "col_labels", colLabels)
	return g
}

// Rows returns the number of rows.
func (g *Grid) Rows() int { return g.rows }

// Cols returns the number of columns.
func (g *Grid) Cols() int { return g.cols }

// Size returns the number of cells.
func (g *Grid) Size() int { return g.rows * g.cols }

// Cell returns the single number that names cell (r, c).
func (g *Grid) Cell(r, c int) int { return r*g.cols + c }

// Row returns the row of a cell number.
func (g *Grid) Row(cell int) int { return cell / g.cols }

// Col returns the column of a cell number.
func (g *Grid) Col(cell int) int { return cell % g.cols }

// IsWall reports whether cell (r, c) is a wall.
func (g *Grid) IsWall(r, c int) bool { return g.wall[g.Cell(r, c)] }

// AddRow adds an empty row at the bottom and returns its index. A table made with row labels
// needs a label for it, g.AddRow("total"); a table without them takes none, g.AddRow().
func (g *Grid) AddRow(label ...string) int {
	if (len(label) > 0) != g.labelledRows {
		panic("a new row needs a label exactly when the table has row labels")
	}
	g.wall = append(g.wall, make([]bool, g.cols)...)
	g.v = append(g.v, make([]int, g.cols)...)
	g.real = append(g.real, make([]float64, g.cols)...)
	g.rows++
	if g.labelledRows {
		g.t.emit("grid.add_row", "id", g.id, "label", optional("AddRow", label, ""))
	} else {
		g.t.emit("grid.add_row", "id", g.id, "label", nil)
	}
	return g.rows - 1
}

// Neighbors yields the open cells above, right of, below and left of cell, in that order, as
// cell numbers, and records each inspection just before the loop body sees it.
func (g *Grid) Neighbors(cell int) iter.Seq[int] {
	line := g.t.line()
	return func(yield func(int) bool) {
		r, c := g.Row(cell), g.Col(cell)
		for _, step := range [4][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}} {
			nr, nc := r+step[0], c+step[1]
			if nr < 0 || nr >= g.rows || nc < 0 || nc >= g.cols || g.wall[g.Cell(nr, nc)] {
				continue
			}
			g.t.emitAt(line, "grid.inspect", "id", g.id, "r", nr, "c", nc)
			if !yield(g.Cell(nr, nc)) {
				return
			}
		}
	}
}

// Get returns the cell's value, recorded as a read (0 if it was never set).
func (g *Grid) Get(r, c int) int {
	g.t.emit("grid.get", "id", g.id, "r", r, "c", c)
	return g.v[g.Cell(r, c)]
}

// Value returns the cell's value, untraced.
func (g *Grid) Value(r, c int) int { return g.v[g.Cell(r, c)] }

// Set writes an integer into a cell.
func (g *Grid) Set(r, c, value int) {
	g.v[g.Cell(r, c)] = value
	g.real[g.Cell(r, c)] = float64(value)
	g.t.emit("grid.set", "id", g.id, "r", r, "c", c, "value", value)
}

// Clear shows the cell empty again. Its value reads as 0.
func (g *Grid) Clear(r, c int) {
	g.v[g.Cell(r, c)] = 0
	g.real[g.Cell(r, c)] = 0
	g.t.emit("grid.set", "id", g.id, "r", r, "c", c, "value", nil)
}

// GetReal returns the real value of a cell, recorded as a read.
func (g *Grid) GetReal(r, c int) float64 {
	g.t.emit("grid.get", "id", g.id, "r", r, "c", c)
	return g.real[g.Cell(r, c)]
}

// RealValue returns the real value of a cell, untraced.
func (g *Grid) RealValue(r, c int) float64 { return g.real[g.Cell(r, c)] }

// SetReal writes a real number into a cell. Its integer value is the number truncated.
func (g *Grid) SetReal(r, c int, value float64) {
	g.real[g.Cell(r, c)] = value
	g.v[g.Cell(r, c)] = int(value)
	g.t.emit("grid.set", "id", g.id, "r", r, "c", c, "value", value)
}

// SetText shows a short text in a cell, such as "∞", "T" or an arrow. Its value reads as 0.
func (g *Grid) SetText(r, c int, text string) {
	g.v[g.Cell(r, c)] = 0
	g.real[g.Cell(r, c)] = 0
	g.t.emit("grid.text", "id", g.id, "r", r, "c", c, "text", text)
}

// Mark gives a cell a state until it is marked again.
func (g *Grid) Mark(r, c int, state string) {
	g.t.emit("grid.mark", "id", g.id, "r", r, "c", c, "state", state)
}

// SetCell is Set for a cell given by its number.
func (g *Grid) SetCell(cell, value int) { g.Set(g.Row(cell), g.Col(cell), value) }

// MarkCell is Mark for a cell given by its number.
func (g *Grid) MarkCell(cell int, state string) { g.Mark(g.Row(cell), g.Col(cell), state) }
