// Gossip (epidemic) protocol: a rumour starts at one node. In every round each node that is still
// spreading it tells a few neighbours chosen at random (push); in pull mode every node that has not
// heard it asks a random neighbour. Nobody coordinates, yet on a well-connected network the rumour
// reaches everyone in a number of rounds that grows like the logarithm of the size.
package gossipprotocol

import (
	"strconv"

	"algoviz"
)

// gossip spreads a rumour from source and returns the round in which each node heard it (-1 if
// never). mode is "push", "pull" or "push-pull". Each spreader pushes to fanout random neighbours a
// round; with stop > 0, a spreader that finds it told someone who already knew loses interest with
// probability 1 / stop.
func gossip(g *algoviz.Graph, t *algoviz.Tracer, seed uint64, source int, mode string, fanout, stop, maxRounds int) []int {
	n := g.Size()
	neighbours := make([][]int, n)
	for _, e := range g.Edges() {
		neighbours[e.U] = append(neighbours[e.U], e.V)
		neighbours[e.V] = append(neighbours[e.V], e.U)
	}
	prng := algoviz.NewPrng(seed)
	push := mode != "pull"
	pull := mode != "push"
	heard := make([]int, n) // the round each node heard the rumour
	for u := range heard {
		heard[u] = -1
	}
	spreading := make([]bool, n)
	chart := t.Plot("informed", []string{"informed"}, "round", "nodes")

	heard[source] = 0
	spreading[source] = true
	g.MarkNode(source, "done")
	g.SetValue(source, 0)
	informed := 1
	chart.Add("informed", 0, float64(informed))
	rounds := 0
	for informed < n && rounds < maxRounds {
		anyone := false
		for u := 0; u < n; u++ {
			anyone = anyone || spreading[u]
		}
		if !pull && !anyone {
			break // nobody is telling the rumour any more
		}
		rounds++
		t.Set("round", rounds)
		var told []int // nodes that heard it this round; they spread it from the next round on
		if push {
			for u := 0; u < n; u++ {
				mine := neighbours[u]
				if !spreading[u] || len(mine) == 0 {
					continue
				}
				for k := 0; k < fanout; k++ {
					v := mine[prng.NextInt(len(mine))]
					g.Inspect(u, v)
					if heard[v] == -1 {
						heard[v] = rounds
						told = append(told, v)
						g.MarkEdge(u, v, "tree")
						g.MarkNode(v, "frontier")
						g.SetValue(v, float64(rounds))
					} else if stop > 0 && prng.NextInt(stop) == 0 {
						spreading[u] = false // it already knew: lose interest
						g.MarkNode(u, "visited")
						break
					}
				}
			}
		}
		if pull {
			for v := 0; v < n; v++ {
				mine := neighbours[v]
				if heard[v] != -1 || len(mine) == 0 {
					continue
				}
				u := mine[prng.NextInt(len(mine))]
				g.Inspect(v, u)
				if heard[u] != -1 && heard[u] < rounds { // u knew before this round began
					heard[v] = rounds
					told = append(told, v)
					g.MarkEdge(u, v, "tree")
					g.MarkNode(v, "frontier")
					g.SetValue(v, float64(rounds))
				}
			}
		}
		for _, v := range told {
			spreading[v] = true
			g.MarkNode(v, "done")
		}
		informed += len(told)
		chart.Add("informed", float64(rounds), float64(informed))
	}

	if informed == n {
		t.Note("Every node has heard the rumour after " + strconv.Itoa(rounds) + " rounds")
	} else {
		t.Note(strconv.Itoa(n-informed) + " of " + strconv.Itoa(n) + " nodes have not heard the rumour")
	}
	return heard
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Informed")
	t.Legend("frontier", "Just heard")
	t.Legend("visited", "Lost interest")
	t.Legend("tree", "Told")
	g := t.Graph("network", input.Get("graph"))
	gossip(g, t, uint64(input.Get("seed").Int()), input.Get("source").Int(), input.Get("mode").Str(),
		input.Get("fanout").Int(), input.Get("stop").Int(), input.Get("max_rounds").Int())
}
