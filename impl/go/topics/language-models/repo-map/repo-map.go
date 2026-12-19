// Repo map: choose which files of a repository to outline for the model. Files are nodes and an
// edge runs from a file to each file it refers to. Rank the files by personalised PageRank, a walk
// along the references that keeps restarting at the files in the conversation, then take outlines in
// rank order until the token budget is full.
//
// No language model runs here. The graph and the outlines are scripted, and a token is a word.
package repomap

import (
	"math"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// Typed variables, not constants: 1.0 - damping must round as it does at run time in the other languages.
var (
	damping    = 0.85   // the share of a file's rank that follows its references; the rest restarts
	tolerance  = 0.0001 // stop when a round changes the ranks by less than this in total
	chatWeight = 50.0   // extra restart weight for a file in the conversation; every file has 1 to begin with
)

const (
	maxRounds   = 100
	shownRounds = 2 // rounds recorded in full before the trace skips ahead
)

type conversation struct {
	name  string
	files []int
}

// countWords counts the tokens of an outline, counting a token as a word.
func countWords(text string) int {
	count := 0
	for _, word := range strings.Split(text, " ") {
		if word != "" {
			count++
		}
	}
	return count
}

// restartWeights says where the walk restarts: mostly at the conversation's files, evenly everywhere without any.
func restartWeights(n int, files []int) []float64 {
	weight := make([]float64, n)
	for f := range weight {
		weight[f] = 1.0
	}
	for _, f := range files {
		weight[f] += chatWeight
	}
	total := 0.0
	for f := 0; f < n; f++ {
		total += weight[f]
	}
	for f := 0; f < n; f++ {
		weight[f] = weight[f] / total
	}
	return weight
}

// personalisedPagerank ranks every file. The ranks are positive and add up to 1.
func personalisedPagerank(g *algoviz.Graph, restart []float64, t *algoviz.Tracer) []float64 {
	n := g.Size()
	links := make([][]int, n) // the files each file refers to
	for _, e := range g.Edges() {
		links[e.U] = append(links[e.U], e.V)
	}
	rank := slices.Clone(restart)
	for u := 0; u < n; u++ {
		g.SetValue(u, rank[u])
	}
	rounds := 0
	change := 1.0
	for change >= tolerance && rounds < maxRounds {
		rounds++
		if rounds == shownRounds+1 {
			t.Note("Each round moves less than the one before. The trace skips ahead to the round where the ranks settle")
			t.Pause()
		}
		stranded := 0.0 // rank held by files that refer to nothing
		for u := 0; u < n; u++ {
			if len(links[u]) == 0 {
				stranded += rank[u]
			}
		}
		newRank := make([]float64, n)
		for v := 0; v < n; v++ {
			newRank[v] = (1.0-damping)*restart[v] + damping*stranded*restart[v]
		}
		for u := 0; u < n; u++ {
			if len(links[u]) > 0 {
				gift := damping * rank[u] / float64(len(links[u]))
				for _, v := range links[u] {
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
	}
	t.Resume()
	if rounds > shownRounds {
		for u := 0; u < n; u++ {
			g.SetValue(u, rank[u])
		}
	}
	return rank
}

// byRank lists the files from highest rank to lowest, earlier file first among equals.
func byRank(rank []float64) []int {
	var order []int
	for f := range rank {
		at := len(order)
		for at > 0 && rank[order[at-1]] < rank[f] {
			at--
		}
		order = slices.Insert(order, at, f)
	}
	return order
}

// buildMaps returns, for each conversation in turn, the files whose outlines go in the map, best first.
func buildMaps(g *algoviz.Graph, outlines []string, budget int, conversations []conversation, t *algoviz.Tracer) [][]int {
	n := g.Size()
	var tokens []int
	for _, outline := range outlines {
		tokens = append(tokens, countWords(outline))
	}
	var labels []string
	for f := 0; f < n; f++ {
		labels = append(labels, g.Label(f))
	}
	var names []string
	for _, c := range conversations {
		names = append(names, c.name)
	}
	ranks := t.Table("rank in thousandths", labels, names)
	repoMap := t.Table("repo map", []string{}, []string{"conversation", "tokens", "total"})
	t.Set("token budget", budget)
	var maps [][]int
	for c := 0; c < len(conversations); c++ {
		files := conversations[c].files
		if c > 0 {
			for f := 0; f < n; f++ {
				g.MarkNode(f, "idle")
			}
		}
		t.Set("conversation", conversations[c].name)
		for _, f := range files {
			g.MarkNode(f, "target")
			ranks.Mark(f, c, "target")
		}
		rank := personalisedPagerank(g, restartWeights(n, files), t)
		for f := 0; f < n; f++ {
			ranks.Set(f, c, int(rank[f]*1000.0+0.5))
		}

		// Take outlines in rank order until the next one does not fit.
		var chosen []int
		used := 0
		for _, f := range byRank(rank) {
			if slices.Contains(files, f) {
				continue // the model already has the whole file
			}
			if used+tokens[f] > budget {
				g.MarkNode(f, "rejected")
				ranks.Mark(f, c, "rejected")
				t.Note(g.Label(f) + " is next by rank, but its " + strconv.Itoa(tokens[f]) + " tokens would take the map past " +
					"the budget of " + strconv.Itoa(budget) + ": the map is full at " + strconv.Itoa(used))
				break
			}
			used += tokens[f]
			chosen = append(chosen, f)
			g.MarkNode(f, "done")
			ranks.Mark(f, c, "done")
			row := repoMap.AddRow(outlines[f])
			repoMap.Set(row, 0, c+1)
			repoMap.Set(row, 1, tokens[f])
			repoMap.Set(row, 2, used)
		}
		t.Set("map tokens", used)
		maps = append(maps, chosen)
	}
	return maps
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "In the conversation")
	t.Legend("done", "In the map")
	t.Legend("rejected", "Does not fit")
	g := t.Graph("repo", input.Get("graph"))
	outlines := input.Get("outlines").Strs()
	var conversations []conversation
	for _, item := range input.Get("conversations").Items() {
		conversations = append(conversations, conversation{item.Get("name").Str(), item.Get("files").Ints()})
	}
	buildMaps(g, outlines, input.Get("budget").Int(), conversations, t)
}
