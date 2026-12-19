// Generating balanced parentheses: every string of n pairs, by backtracking on two counts.
//
// Add "(" while fewer than n have been opened, and ")" while fewer have been closed than opened.
// With prune false the second rule becomes "while fewer than n have been closed", and every
// complete string has to be checked at the end instead.
package balancedparentheses

import "algoviz"

type generator struct {
	n      int
	prune  bool
	prefix *algoviz.Text  // the string built so far, edited in place
	tree   *algoviz.Nodes // one node per prefix tried: "(" to the left, ")" to the right
	t      *algoviz.Tracer
	found  []string
}

func (g *generator) generate(node *algoviz.Node, opened, closed int) {
	t := g.t
	t.Enter("generate", "open", opened, "close", closed)
	if opened+closed == 2*g.n {
		if g.prune || g.balanced() {
			node.Mark("done")
			g.found = append(g.found, g.prefix.String())
			t.Set("found", len(g.found))
		} else {
			node.Mark("rejected")
		}
		t.Exit()
		return
	}
	if opened < g.n {
		g.extend(node, '(', opened+1, closed)
	}
	limit := g.n
	if g.prune {
		limit = opened
	}
	if closed < limit {
		g.extend(node, ')', opened, closed+1)
	}
	t.Exit()
}

// extend appends the bracket, explores everything that follows it, then takes it off again.
func (g *generator) extend(node *algoviz.Node, bracket byte, opened, closed int) {
	child := g.tree.Create(0, string(rune(bracket)))
	if bracket == '(' {
		node.SetLeft(child)
	} else {
		node.SetRight(child)
	}
	g.prefix.Append(string(rune(bracket)))
	g.generate(child, opened, closed)
	g.prefix.Remove(g.prefix.Len()-1, 1) // backtrack
}

// balanced: read the string left to right: is no ")" ever without an earlier "(" to match?
func (g *generator) balanced() bool {
	depth := 0
	for i := 0; i < g.prefix.Len(); i++ {
		if g.prefix.Get(i) == '(' {
			depth++
		} else {
			depth--
		}
		if depth < 0 {
			return false
		}
	}
	return true
}

// solve returns every balanced string of n pairs of parentheses, in lexicographic order ("(" before ")").
func solve(n int, prune bool, t *algoviz.Tracer) []string {
	prefix := t.Text("prefix", "")
	tree := t.Nodes("choices", "tree")
	g := &generator{n: n, prune: prune, prefix: prefix, tree: tree, t: t}
	g.generate(tree.Create(0, "*"), 0, 0)
	return g.found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prune := !input.Has("prune") || input.Get("prune").Bool()
	solve(input.Get("n").Int(), prune, t)
}
