// PageRank: a page is important if important pages link to it. Repeat the sharing-out until the
// ranks settle.
package pagerank

import (
	"math"
	"strconv"

	"algoviz"
)

const damping = 0.85    // the share of a page's rank that follows its links; the rest is spread over all pages
const tolerance = 0.001 // stop when a round changes the ranks by less than this in total
const maxRounds = 100

// pagerank returns the rank of every page. The ranks are positive and add up to 1.
func pagerank(g *algoviz.Graph, t *algoviz.Tracer) []float64 {
	n := g.Size()
	links := make([][]int, n) // the pages each page links to
	for _, edge := range g.Edges() {
		links[edge.U] = append(links[edge.U], edge.V)
	}
	for u := 0; u < n; u++ {
		if len(links[u]) == 0 {
			t.Note(g.Label(u) + " links to nothing. Its rank is shared among all pages, as if it linked to every one")
		}
	}

	rank := make([]float64, n)
	for u := 0; u < n; u++ {
		rank[u] = 1.0 / float64(n)
		g.SetValue(u, rank[u])
	}
	chart := t.Plot("change", []string{"total change"}, "round", "total change")
	t.Set("tolerance", tolerance)
	rounds := 0
	change := 1.0
	for change >= tolerance && rounds < maxRounds {
		rounds++
		t.Set("round", rounds)
		stranded := 0.0 // rank held by pages with no links
		for u := 0; u < n; u++ {
			if len(links[u]) == 0 {
				stranded += rank[u]
			}
		}
		// Every page starts the round with the same small amount, whoever links to it.
		share := (1.0-damping)/float64(n) + damping*stranded/float64(n)
		newRank := make([]float64, n)
		for u := range newRank {
			newRank[u] = share
		}
		for u := 0; u < n; u++ {
			if len(links[u]) > 0 {
				gift := damping * rank[u] / float64(len(links[u]))
				for _, v := range links[u] {
					if rounds == 1 {
						g.Inspect(u, v)
					}
					newRank[v] += gift
				}
			}
		}

		change = 0.0
		for u := 0; u < n; u++ {
			change += math.Abs(newRank[u] - rank[u])
			rank[u] = newRank[u]
			g.SetValue(u, rank[u])
		}
		chart.Add("total change", float64(rounds), change)
	}

	if change < tolerance {
		t.Note("The last round moved less than the tolerance in total: the ranks have settled after " +
			strconv.Itoa(rounds) + " rounds")
	}
	return rank
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	pagerank(t.Graph("g", input.Get("graph")), t)
}
