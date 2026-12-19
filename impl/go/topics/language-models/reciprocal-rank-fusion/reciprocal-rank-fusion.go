// Reciprocal rank fusion: merge a keyword ranking and a semantic ranking of the same documents.
// Every list that returned a document gives it 1 / (k + its rank there); the sums decide the final order.
// Only ranks are used, so the two searches' scores need not be on the same scale.
package reciprocalrankfusion

import (
	"slices"
	"strconv"

	"algoviz"
)

var sources = []string{"keyword", "semantic"}
var scoreCol = []int{0, 2} // the column of each search's own score
var rankCol = []int{1, 3}  // the column of the document's rank in each search

const (
	fusedCol = 4
	finalCol = 5
)

var shown = 1000.0 // the table shows fused scores times 1000: a cell has room for three digits

// ranking lists the documents with a positive score, best first. Equal scores keep their original order.
func ranking(scores []float64) []int {
	var order []int
	for d := 0; d < len(scores); d++ {
		if scores[d] > 0.0 {
			place := len(order)
			for place > 0 && scores[d] > scores[order[place-1]] {
				place--
			}
			order = slices.Insert(order, place, d)
		}
	}
	return order
}

// fuse gives each document's fused score: the sum of 1 / (k + rank) over the lists it appears in.
func fuse(table *algoviz.Grid, rankings [][]int, k float64, documents int) []float64 {
	fused := make([]float64, documents)
	for source := 0; source < len(rankings); source++ {
		for position := 0; position < len(rankings[source]); position++ {
			d := rankings[source][position]
			rank := position + 1
			table.Set(d, rankCol[source], rank)
			fused[d] += 1.0 / (k + float64(rank))
			table.SetReal(d, fusedCol, shown*fused[d])
		}
	}
	return fused
}

func placeName(rank int) string {
	if rank == 0 {
		return "not returned"
	}
	return "rank " + strconv.Itoa(rank)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	names := input.Get("documents").Strs()
	count := len(names)
	k := input.Get("k").Int()
	table := t.Table("fusion", names,
		[]string{"keyword score", "keyword rank", "semantic score", "semantic rank", "fused x 1000", "final rank"})
	t.Legend("path", "Winner")
	t.Set("k", k)

	// What each search reports. A score of 0 means that search did not return the document.
	scores := make([][]float64, len(sources))
	for source := 0; source < len(sources); source++ {
		reported := input.Get(sources[source]).Items()
		scores[source] = make([]float64, count)
		for d := 0; d < count; d++ {
			scores[source][d] = reported[d].Float()
		}
	}
	for source := 0; source < len(sources); source++ {
		for d := 0; d < count; d++ {
			if scores[source][d] > 0.0 {
				table.SetReal(d, scoreCol[source], scores[source][d])
			} else {
				table.SetText(d, scoreCol[source], "-")
			}
		}
	}

	var rankings [][]int
	for source := 0; source < len(sources); source++ {
		rankings = append(rankings, ranking(scores[source]))
	}
	fused := fuse(table, rankings, float64(k), count)
	order := ranking(fused)
	for position := 0; position < len(order); position++ {
		table.Set(order[position], finalCol, position+1)
	}
	if len(order) > 0 {
		winner := order[0]
		table.Mark(winner, fusedCol, "path")
		table.Mark(winner, finalCol, "path")
		t.Note(names[winner] + " wins: keyword " + placeName(table.Value(winner, rankCol[0])) + ", semantic " +
			placeName(table.Value(winner, rankCol[1])))
	}
}
