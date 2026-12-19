// Rotary position encoding: a query at position m and a key at position n are each turned by an
// angle proportional to their position before their dot product is taken. The product then depends
// only on the distance n - m: move both by the same amount and the score does not change. Adding a
// position vector instead, the older way, gives a score that changes when both are moved.
//
// Only the position arithmetic is shown: the query and key vectors are given, no model computes them.
package rotarypositionencoding

import (
	"math"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	queryAtCol  = 0 // the first columns of the scores table; the score is in the last
	keyAtCol    = 1
	distanceCol = 2
)

// pair is one two-dimensional slice of the query and the key, and the angle one position turns it by.
type pair struct {
	query, key [2]float64
	theta      float64
}

// rounded is the value to three decimal places, so that scores that differ only in the last bits read the same.
func rounded(value float64) float64 {
	return math.Floor(value*1000.0+0.5) / 1000.0
}

// rotate turns the vector anticlockwise by the angle.
func rotate(v [2]float64, angle float64) [2]float64 {
	c := fmath.Cos(angle)
	s := fmath.Sin(angle)
	return [2]float64{v[0]*c - v[1]*s, v[0]*s + v[1]*c}
}

// rotary is rotary encoding: turn the vector by position * theta.
func rotary(v [2]float64, position int, theta float64) [2]float64 {
	return rotate(v, float64(position)*theta)
}

// additive is absolute encoding: add the position's own vector, (cos, sin) of position * theta.
func additive(v [2]float64, position int, theta float64) [2]float64 {
	x := v[0] + fmath.Cos(float64(position)*theta)
	y := v[1] + fmath.Sin(float64(position)*theta)
	return [2]float64{x, y}
}

func encode(v [2]float64, position int, theta float64, mode string) [2]float64 {
	if mode == "rotary" {
		return rotary(v, position, theta)
	}
	return additive(v, position, theta)
}

// score is the attention score of a query at position m with a key at position n: the dot products of
// the encoded pairs, added up.
func score(pairs []pair, m, n int, mode string) float64 {
	total := 0.0
	for _, p := range pairs {
		q := encode(p.query, m, p.theta, mode)
		k := encode(p.key, n, p.theta, mode)
		total += q[0]*k[0] + q[1]*k[1]
	}
	return total
}

// compare scores every case, showing each pair's query and key where the encoding puts them.
func compare(pairs []pair, cases [][2]int, mode string, planes []*algoviz.Plane, table *algoviz.Grid,
	chart *algoviz.Plot) []float64 {
	var dots [][2]int
	for p := range pairs {
		q := planes[p].AddPoint(pairs[p].query[0], pairs[p].query[1], "q", "diamond")
		k := planes[p].AddPoint(pairs[p].key[0], pairs[p].key[1], "k", "dot")
		dots = append(dots, [2]int{q, k})
	}
	last := table.Cols() - 1 // the column of the score
	var scores []float64
	for i := range cases {
		m := cases[i][0]
		n := cases[i][1]
		row := table.AddRow(strconv.Itoa(i + 1))
		table.Set(row, queryAtCol, m)
		table.Set(row, keyAtCol, n)
		table.Set(row, distanceCol, n-m)
		for p := range pairs {
			pr := pairs[p]
			plane := planes[p]
			q := encode(pr.query, m, pr.theta, mode)
			k := encode(pr.key, n, pr.theta, mode)
			plane.Move(dots[p][0], q[0], q[1])
			plane.Path("query", [][2]float64{{0.0, 0.0}, {q[0], q[1]}}, false, "pivot")
			plane.Move(dots[p][1], k[0], k[1])
			plane.Path("key", [][2]float64{{0.0, 0.0}, {k[0], k[1]}}, false, "tree")
			plane.Pair(dots[p][0], dots[p][1])
			if len(pairs) > 1 {
				table.SetReal(row, distanceCol+1+p, rounded(q[0]*k[0]+q[1]*k[1]))
			}
		}
		value := rounded(score(pairs, m, n, mode))
		scores = append(scores, value)
		table.SetReal(row, last, value)
		// Does this case score the same as an earlier one with the same distance between the positions?
		for j := 0; j < i; j++ {
			if cases[j][1]-cases[j][0] == n-m {
				if scores[j] == value {
					table.Mark(row, last, "done")
				} else {
					table.Mark(row, last, "rejected")
				}
				break
			}
		}
		chart.Add("score", float64(i+1), value)
	}
	return scores
}

func vector(item algoviz.JSON) [2]float64 {
	return [2]float64{item.At(0).Float(), item.At(1).Float()}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Query")
	t.Legend("tree", "Key")
	t.Legend("done", "Same distance, same score")
	t.Legend("rejected", "Same distance, different score")
	var pairs []pair
	for _, p := range input.Get("pairs").Items() {
		pairs = append(pairs, pair{vector(p.Get("query")), vector(p.Get("key")), p.Get("theta").Float()})
	}
	mode := input.Get("mode").Str()
	var cases [][2]int
	for _, item := range input.Get("cases").Items() {
		cases = append(cases, [2]int{item.At(0).Int(), item.At(1).Int()})
	}
	var planes []*algoviz.Plane
	columns := []string{"query at", "key at", "distance"}
	for p := range pairs {
		name := "vectors"
		if len(pairs) > 1 {
			name = "pair " + strconv.Itoa(p+1)
		}
		planes = append(planes, t.Plane(name, input.Get("plane")))
		if len(pairs) > 1 {
			columns = append(columns, "pair "+strconv.Itoa(p+1))
		}
	}
	columns = append(columns, "score")
	table := t.Table("scores", []string{}, columns)
	chart := t.Plot("score of each case", []string{"score"}, "case", "score")
	t.Set("encoding", mode)
	compare(pairs, cases, mode, planes, table, chart)
}
