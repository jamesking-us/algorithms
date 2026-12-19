// Simplex method: walk from corner to corner of the feasible region, each step improving the objective, until no neighbour is better.
package simplexmethod

import (
	"math"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const epsilon = 1e-9 // entries closer to zero than this count as zero

var names = []string{"x", "y"}

// simplex is the tableau of a problem "maximise c·(x, y) subject to A·(x, y) <= b, x >= 0, y >= 0", with b >= 0.
//
// One row per constraint and a last row for the objective, z; one column each for x and y,
// one slack column per constraint, and the right-hand side. Starting with every slack basic
// puts the walk at the corner (0, 0).
type simplex struct {
	tableau *algoviz.Grid
	t       *algoviz.Tracer
	m       int
	rhs     int   // the column of the right-hand side
	basis   []int // which variable each row solves for: slack r to begin with
}

func newSimplex(tableau *algoviz.Grid, t *algoviz.Tracer, constraints [][3]float64, objective [2]float64) *simplex {
	m := len(constraints)
	s := &simplex{tableau: tableau, t: t, m: m, rhs: m + 2, basis: make([]int, m)}
	for r := 0; r < m; r++ {
		s.basis[r] = 2 + r
	}
	for r := 0; r < m; r++ {
		for c := 0; c <= s.rhs; c++ {
			value := 0.0
			if c < 2 {
				value = constraints[r][c]
			} else if c == 2+r {
				value = 1.0
			} else if c == s.rhs {
				value = constraints[r][2]
			}
			tableau.SetReal(r, c, value)
		}
	}
	// The objective row holds z - c·(x, y) = 0: a negative entry is a variable worth increasing.
	for c := 0; c <= s.rhs; c++ {
		if c < 2 {
			tableau.SetReal(m, c, 0.0-objective[c])
		} else {
			tableau.SetReal(m, c, 0.0)
		}
	}
	return s
}

func variable(c int) string {
	if c < 2 {
		return names[c]
	}
	return "s" + strconv.Itoa(c-1)
}

func (s *simplex) basisNames() string {
	var out []string
	for _, c := range s.basis {
		out = append(out, variable(c))
	}
	return strings.Join(out, ", ")
}

// corner says where the walk is: each basic variable equals its row's right-hand side, the others are 0.
func (s *simplex) corner() [2]float64 {
	at := [2]float64{0.0, 0.0}
	for r := 0; r < s.m; r++ {
		if s.basis[r] < 2 {
			at[s.basis[r]] = s.tableau.RealValue(r, s.rhs)
		}
	}
	return at
}

// entering is the column with the most negative entry in the objective row (Dantzig's rule), or -1 if
// none is negative.
func (s *simplex) entering() int {
	best := -1
	lowest := -epsilon
	for c := 0; c < s.rhs; c++ {
		value := s.tableau.GetReal(s.m, c)
		if value < lowest {
			best = c
			lowest = value
		}
	}
	return best
}

// leaving is the ratio test: the row that limits how far the entering variable can grow, or -1 if
// nothing does.
//
// Only rows with a positive entry in the column limit it; the limit is rhs / entry. Of
// equal limits the upper row wins.
func (s *simplex) leaving(column int) int {
	best := -1
	smallest := 0.0
	for r := 0; r < s.m; r++ {
		entry := s.tableau.GetReal(r, column)
		if entry > epsilon {
			ratio := s.tableau.GetReal(r, s.rhs) / entry
			s.t.Set("ratio", ratio)
			if best < 0 || ratio < smallest {
				best = r
				smallest = ratio
			}
		}
	}
	return best
}

// pivot makes column basic in row: scale the row so the pivot is 1, then clear the column from every
// other row.
func (s *simplex) pivot(row, column int) {
	s.tableau.Mark(row, column, "pivot")
	p := s.tableau.RealValue(row, column)
	for c := 0; c <= s.rhs; c++ {
		s.tableau.SetReal(row, c, s.tableau.RealValue(row, c)/p)
	}
	for r := 0; r <= s.m; r++ {
		factor := s.tableau.RealValue(r, column)
		if r == row || factor == 0.0 {
			continue
		}
		for c := 0; c <= s.rhs; c++ {
			s.tableau.SetReal(r, c, s.tableau.RealValue(r, c)-factor*s.tableau.RealValue(row, c))
		}
	}
	s.tableau.Mark(row, column, "idle")
	s.basis[row] = column
	s.t.Set("basis", s.basisNames())
}

// decimal writes the number to two decimal places without trailing zeros, the same way in every language.
func decimal(value float64) string {
	hundredths := int(math.Floor(math.Abs(value)*100.0 + 0.5))
	text := strconv.Itoa(hundredths / 100)
	if hundredths%100 != 0 {
		text += "." + strconv.Itoa(hundredths%100/10)
		if hundredths%10 != 0 {
			text += strconv.Itoa(hundredths % 10)
		}
	}
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

// describe writes a constraint as text, such as "x + 2y <= 8".
func describe(a, b, rhs float64) string {
	text := ""
	coefficients := [2]float64{a, b}
	for k := 0; k < 2; k++ {
		coefficient := coefficients[k]
		if coefficient == 0.0 {
			continue
		}
		if text != "" {
			if coefficient < 0.0 {
				text += " - "
			} else {
				text += " + "
			}
		} else if coefficient < 0.0 {
			text += "-"
		}
		if math.Abs(coefficient) != 1.0 {
			text += decimal(math.Abs(coefficient))
		}
		text += names[k]
	}
	return text + " <= " + decimal(rhs)
}

// line gives two points on the line a·x + b·y = rhs, on opposite edges of the plane.
func line(plane *algoviz.Plane, a, b, rhs float64) [][2]float64 {
	if math.Abs(b) >= math.Abs(a) {
		return [][2]float64{
			{plane.XMin(), (rhs - a*plane.XMin()) / b},
			{plane.XMax(), (rhs - a*plane.XMax()) / b}}
	}
	return [][2]float64{
		{(rhs - b*plane.YMin()) / a, plane.YMin()},
		{(rhs - b*plane.YMax()) / a, plane.YMax()}}
}

// clip keeps the part of a convex polygon where a·x + b·y <= rhs (one step of Sutherland-Hodgman clipping).
func clip(polygon [][2]float64, a, b, rhs float64) [][2]float64 {
	var kept [][2]float64
	for k := range polygon {
		px := polygon[k][0]
		py := polygon[k][1]
		qx := polygon[(k+1)%len(polygon)][0]
		qy := polygon[(k+1)%len(polygon)][1]
		pOver := a*px + b*py - rhs // how far each end is past the line; <= 0 is inside
		qOver := a*qx + b*qy - rhs
		if pOver <= 0.0 {
			kept = append(kept, [2]float64{px, py})
		}
		if (pOver <= 0.0) != (qOver <= 0.0) {
			// Where the edge from p to q crosses the line.
			// One end is inside and one is not, so pOver - qOver is never 0.
			share := pOver / (pOver - qOver)
			kept = append(kept, [2]float64{px + share*(qx-px), py + share*(qy-py)})
		}
	}
	return kept
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var constraints [][3]float64
	for _, row := range input.Get("constraints").Items() {
		constraints = append(constraints, [3]float64{row.At(0).Float(), row.At(1).Float(), row.At(2).Float()})
	}
	goal := input.Get("objective")
	objective := [2]float64{goal.At(0).Float(), goal.At(1).Float()}
	m := len(constraints)
	plane := t.Plane("feasible region", input.Get("plane"))

	// The feasible region: the plane's rectangle cut down by x >= 0, y >= 0 and every constraint.
	region := [][2]float64{
		{plane.XMin(), plane.YMin()},
		{plane.XMax(), plane.YMin()},
		{plane.XMax(), plane.YMax()},
		{plane.XMin(), plane.YMax()}}
	region = clip(region, -1.0, 0.0, 0.0)
	region = clip(region, 0.0, -1.0, 0.0)
	for _, constraint := range constraints {
		region = clip(region, constraint[0], constraint[1], constraint[2])
		plane.Path(describe(constraint[0], constraint[1], constraint[2]), line(plane, constraint[0], constraint[1], constraint[2]), false, nil)
	}
	plane.Path("feasible region", region, true, "done")

	var rows []string
	columns := slices.Clone(names)
	for r := 0; r < m; r++ {
		rows = append(rows, "row "+strconv.Itoa(r+1))
		columns = append(columns, "s"+strconv.Itoa(r+1))
	}
	rows = append(rows, "z")
	columns = append(columns, "rhs")
	tableau := t.Table("tableau", rows, columns)
	s := newSimplex(tableau, t, constraints, objective)
	t.Set("basis", s.basisNames())
	corner := plane.AddPoint(0.0, 0.0, "corner", "diamond")
	plane.Path("route", [][2]float64{{0.0, 0.0}}, false, "path")
	// Every point of this line has the same objective value as the corner: the walk pushes it outwards.
	plane.Path("objective", line(plane, objective[0], objective[1], 0.0), false, "frontier")
	t.Set("z", 0.0)

	maxPivots := input.Get("max_pivots").Int()
	for pivots := 0; pivots <= maxPivots; pivots++ {
		column := s.entering()
		if column < 0 {
			t.Note("No entry of the objective row is negative: no neighbouring corner is better, so this one is optimal")
			plane.Mark(corner, "done")
			return
		}
		if pivots == maxPivots {
			t.Note("Stopped at the limit of " + strconv.Itoa(pivots) + " pivots")
			return
		}
		t.Set("entering", variable(column))
		row := s.leaving(column)
		t.Set("ratio", nil)
		if row < 0 {
			// Nothing limits the entering variable: increase it for ever along this edge.
			at := s.corner()
			dx := 0.0
			if column == 0 {
				dx = 1.0
			}
			dy := 0.0
			if column == 1 {
				dy = 1.0
			}
			for r := 0; r < m; r++ {
				if s.basis[r] < 2 {
					change := -tableau.RealValue(r, column)
					if s.basis[r] == 0 {
						dx = change
					} else {
						dy = change
					}
				}
			}
			reach := (plane.XMax() - plane.XMin()) + (plane.YMax() - plane.YMin())
			plane.Path("unbounded edge", [][2]float64{at, {at[0] + dx*reach, at[1] + dy*reach}}, false, "rejected")
			plane.Mark(corner, "rejected")
			t.Note("No row limits " + variable(column) + ": the objective grows without bound along this edge")
			return
		}
		t.Set("leaving", variable(s.basis[row]))
		s.pivot(row, column)
		at := s.corner()
		plane.Move(corner, at[0], at[1])
		plane.Extend("route", at[0], at[1])
		z := tableau.RealValue(m, s.rhs)
		plane.Path("objective", line(plane, objective[0], objective[1], z), false, "frontier")
		t.Set("z", z)
	}
}
