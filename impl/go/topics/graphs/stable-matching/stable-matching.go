// Stable matching (Gale-Shapley): free proposers propose in order of preference, and each receiver keeps the best offer so far.
package stablematching

import "algoviz"

// matchmaking: proposers are nodes 0 to n - 1 of the graph and receivers nodes n to 2n - 1.
//
// proposerRanks[p][r] is how proposer p ranks receiver r (1 is the favourite), and
// receiverRanks[r][p] how receiver r ranks proposer p. Both are tables on screen.
type matchmaking struct {
	g             *algoviz.Graph
	t             *algoviz.Tracer
	n             int
	proposerRanks *algoviz.Grid
	receiverRanks *algoviz.Grid
	choices       [][]int
	nextChoice    []int // how far down their list each proposer has gone
	partner       []int // the node each node is engaged to, or -1
}

func newMatchmaking(g *algoviz.Graph, t *algoviz.Tracer, proposerRanks, receiverRanks *algoviz.Grid) *matchmaking {
	m := &matchmaking{g: g, t: t, n: g.Size() / 2, proposerRanks: proposerRanks, receiverRanks: receiverRanks}
	n := m.n
	// Each proposer's receivers, favourite first, read off their row of the table.
	m.choices = make([][]int, n)
	for p := 0; p < n; p++ {
		m.choices[p] = make([]int, n)
		for r := 0; r < n; r++ {
			m.choices[p][proposerRanks.Value(p, r)-1] = r
		}
	}
	m.nextChoice = make([]int, n)
	m.partner = make([]int, g.Size())
	for i := range m.partner {
		m.partner[i] = -1
	}
	return m
}

// run proposes until everyone is engaged. Returns each proposer's receiver (0 to n - 1) and the number of proposals.
func (m *matchmaking) run() ([]int, int) {
	g, t, n := m.g, m.t, m.n
	free := t.Queue("free", "g")
	for p := 0; p < n; p++ {
		free.Push(p)
	}
	proposals := 0
	for !free.Empty() {
		p := free.Pop()
		r := m.choices[p][m.nextChoice[p]] // the best receiver p has not yet proposed to
		m.nextChoice[p]++
		receiver := n + r
		rank := m.proposerRanks.Get(p, r)
		g.Inspect(p, receiver)
		proposals++
		t.Set("proposals", proposals)
		offer := m.receiverRanks.Get(r, p)
		current := m.partner[receiver]
		if current == -1 {
			m.engage(p, r, rank, offer)
			continue
		}
		held := m.receiverRanks.Get(r, current)
		if offer < held {
			// The receiver trades up; the proposer left behind is free again and will try their next choice.
			m.partner[current] = -1
			g.MarkEdge(current, receiver, "rejected")
			m.proposerRanks.Mark(current, r, "rejected")
			g.MarkNode(current, "idle")
			g.ClearValue(current)
			free.Push(current)
			m.engage(p, r, rank, offer)
		} else {
			g.MarkEdge(p, receiver, "rejected")
			m.proposerRanks.Mark(p, r, "rejected")
			free.Push(p)
		}
	}
	return m.finish(), proposals
}

// engage: proposer p and receiver r are engaged, for now. Each node shows how it ranks its partner.
func (m *matchmaking) engage(p, r, rank, offer int) {
	g := m.g
	receiver := m.n + r
	m.partner[p] = receiver
	m.partner[receiver] = p
	g.MarkEdge(p, receiver, "frontier")
	g.MarkNode(p, "visited")
	g.MarkNode(receiver, "visited")
	g.SetValue(p, float64(rank))
	g.SetValue(receiver, float64(offer))
}

// finish makes the engagements final, and adds up how each side ranks its partners.
func (m *matchmaking) finish() []int {
	g, n := m.g, m.n
	proposerTotal := 0
	receiverTotal := 0
	var matched []int
	for p := 0; p < n; p++ {
		r := m.partner[p] - n
		matched = append(matched, r)
		g.MarkEdge(p, n+r, "path")
		m.proposerRanks.Mark(p, r, "done")
		m.receiverRanks.Mark(r, p, "done")
		g.MarkNode(p, "done")
		g.MarkNode(n+r, "done")
		proposerTotal += m.proposerRanks.Value(p, r)
		receiverTotal += m.receiverRanks.Value(r, p)
	}
	m.t.Set("proposers' ranks added up", proposerTotal)
	m.t.Set("receivers' ranks added up", receiverTotal)
	return matched
}

// match returns each proposer's partner (0 to n - 1) in the proposer-optimal stable matching, and the number of proposals.
func match(g *algoviz.Graph, t *algoviz.Tracer, proposerRanks, receiverRanks *algoviz.Grid) ([]int, int) {
	return newMatchmaking(g, t, proposerRanks, receiverRanks).run()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	g := t.Graph("g", input.Get("graph"))
	proposerRanks := t.Grid("proposer ranks", input.Get("proposer_ranks"))
	receiverRanks := t.Grid("receiver ranks", input.Get("receiver_ranks"))
	match(g, t, proposerRanks, receiverRanks)
}
