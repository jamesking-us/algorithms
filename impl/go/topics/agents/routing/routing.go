// Routing: classify each incoming request and send it to the handler that specialises in its kind. The
// classifier here is a stand-in for a model: it counts how many of the request's words are on each
// route's keyword list, picks the highest count, and falls back to a default route when no count
// reaches a threshold. Costs are illustrative.
package routing

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const router = 0 // node 0 of the graph; nodes 1 .. m are the routes, and the last node is the default

func split(text string) []string {
	var words []string
	for _, word := range strings.Split(text, " ") {
		if word != "" {
			words = append(words, word)
		}
	}
	return words
}

// keywordScore is how many of the words are keywords of a route. This is the whole of the stand-in classifier.
func keywordScore(words, keywords []string) int {
	score := 0
	for _, word := range words {
		if slices.Contains(keywords, word) {
			score++
		}
	}
	return score
}

// routeRequests routes every request. keywords[r] belongs to route node r + 1, costs[v] is what the handler
// at node v charges for one request, and expected[i] is the node request i was meant for. It returns the
// node chosen for each request, and the total cost.
func routeRequests(g *algoviz.Graph, scores *algoviz.Grid, t *algoviz.Tracer, keywords [][]string, costs []int,
	minScore int, requests []string, expected []int) ([]int, int) {
	m := len(keywords)
	fallback := m + 1
	handled := make([]int, m+2)
	var chosen []int
	cost := 0
	wrong := 0
	last := -1
	for i := 0; i < len(requests); i++ {
		if last >= 0 {
			g.MarkNode(last, "visited")
		}
		row := scores.AddRow(requests[i])
		words := split(requests[i])
		best := fallback
		bestScore := 0
		for r := 0; r < m; r++ {
			g.Inspect(router, r+1)
			score := keywordScore(words, keywords[r])
			scores.Set(row, r, score)
			if score > bestScore { // a tie stays with the earlier route
				bestScore = score
				best = r + 1
			}
		}
		if bestScore < minScore {
			best = fallback // too little evidence for any route
		}
		g.MarkEdge(router, best, "path")
		g.MarkNode(best, "active")
		scores.Mark(row, best-1, "path")
		handled[best]++
		g.SetValue(best, float64(handled[best]))
		cost += costs[best]
		t.Set("cost", cost)
		if best != expected[i] {
			wrong++
			scores.Mark(row, best-1, "rejected")
			t.Note("Misrouted: this request was meant for " + g.Label(expected[i]) + ", but the count sends it to " +
				g.Label(best))
		}
		chosen = append(chosen, best)
		last = best
	}
	dearest := 0
	for v := 1; v <= m+1; v++ {
		dearest = max(dearest, costs[v])
	}
	t.Note(strconv.Itoa(len(requests)-wrong) + " of " + strconv.Itoa(len(requests)) +
		" requests reached the handler they were meant for. The cost is " + strconv.Itoa(cost) +
		"; sending every request to the dearest handler would cost " + strconv.Itoa(len(requests)*dearest))
	return chosen, cost
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Chosen route")
	t.Legend("active", "Handling")
	t.Legend("visited", "Has handled")
	t.Legend("rejected", "Misrouted")
	g := t.Graph("routes", input.Get("graph"))
	var columns []string
	for v := 1; v < g.Size(); v++ {
		columns = append(columns, g.Label(v))
	}
	scores := t.Table("scores", []string{}, columns)
	var keywords [][]string
	for _, list := range input.Get("keywords").Items() {
		keywords = append(keywords, list.Strs())
	}
	items := input.Get("requests").Items()
	var requests []string
	expected := make([]int, len(items))
	for i := 0; i < len(items); i++ {
		requests = append(requests, items[i].Get("text").Str())
		expected[i] = items[i].Get("expected").Int()
	}
	routeRequests(g, scores, t, keywords, input.Get("costs").Ints(), input.Get("min_score").Int(), requests, expected)
}
