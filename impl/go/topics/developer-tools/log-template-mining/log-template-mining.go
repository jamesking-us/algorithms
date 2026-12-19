// Log template mining with a Drain-style parse tree. Each log line is split into tokens and routed
// down a tree of fixed depth: first by its number of tokens, then by its first few tokens (a token
// holding a digit is routed as the wildcard <*>, since it is probably a variable). The leaf it reaches
// holds a short list of templates of that length. The line joins the most similar template if the share
// of positions where the two agree reaches a threshold, and every position where they differ becomes
// <*>; otherwise the line starts a new template. Wildcards in a template count as neither agreeing nor
// differing, as in the original algorithm.
package logtemplatemining

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const wildcard = "<*>"

const (
	lineRow     = 0
	templateRow = 1 // the rows of the comparison table
)

func hasDigit(token string) bool {
	for i := 0; i < len(token); i++ {
		if token[i] >= '0' && token[i] <= '9' {
			return true
		}
	}
	return false
}

func split(line string) []string {
	tokens := []string{}
	for _, token := range strings.Split(line, " ") {
		if token != "" {
			tokens = append(tokens, token)
		}
	}
	return tokens
}

// similarity is how many positions agree, and how many of the template's tokens are wildcards.
func similarity(template, tokens []string) (int, int) {
	same, wildcards := 0, 0
	for k := 0; k < min(len(template), len(tokens)); k++ {
		if template[k] == wildcard {
			wildcards++
		} else if template[k] == tokens[k] {
			same++
		}
	}
	return same, wildcards
}

type miner struct {
	depth         int // how many leading tokens route a line
	threshold     int // in percent
	t             *algoviz.Tracer
	tree          *algoviz.Graph
	root          int
	children      map[int]map[string]int // tree node -> key -> child
	groups        map[int][]int          // leaf node -> the templates in it
	templates     [][]string
	counts        []int
	templateNode  []int // the tree node drawn for each template
	compare       *algoviz.Grid
	shown         [2][]string
	marks         [2][]string
	lit           []int // the tree nodes marked for the current line
	splitNoted    bool
	hasShown      bool   // whether the variables show a template
	shownTemplate string // the template the variables show
}

func newMiner(depth, threshold, width int, t *algoviz.Tracer) *miner {
	m := &miner{depth: depth, threshold: threshold, t: t, children: map[int]map[string]int{}, groups: map[int][]int{}}
	m.tree = t.EmptyGraph("parse tree", true, "layers-down")
	m.root = m.tree.AddNode("root")
	m.children[m.root] = map[string]int{}
	columns := []string{}
	for k := 0; k < width; k++ {
		columns = append(columns, strconv.Itoa(k+1))
	}
	m.compare = t.Table("compare", []string{"line", "template"}, columns)
	for row := 0; row < 2; row++ {
		m.shown[row] = make([]string, width)
		m.marks[row] = make([]string, width)
		for k := 0; k < width; k++ {
			m.marks[row][k] = "idle"
		}
	}
	return m
}

// showRow puts tokens in one row of the comparison table, changing only cells that differ.
func (m *miner) showRow(row int, tokens []string) {
	for k := 0; k < len(m.shown[row]); k++ {
		text := ""
		if k < len(tokens) {
			text = tokens[k]
		}
		if text != m.shown[row][k] {
			if text == "" {
				m.compare.Clear(row, k)
			} else {
				m.compare.SetText(row, k, text)
			}
			m.shown[row][k] = text
		}
		if text == "" {
			m.markCell(row, k, "idle")
		}
	}
}

// showTemplate shows template number (-1 for none) in the variables, if it changes.
func (m *miner) showTemplate(number int) {
	if number < 0 {
		if !m.hasShown {
			return
		}
		m.t.Set("template", nil)
		m.hasShown = false
		return
	}
	text := "T" + strconv.Itoa(number+1) + ": " + strings.Join(m.templates[number], " ")
	if m.hasShown && text == m.shownTemplate {
		return
	}
	m.t.Set("template", text)
	m.hasShown = true
	m.shownTemplate = text
}

func (m *miner) markCell(row, k int, state string) {
	if m.marks[row][k] != state {
		m.compare.Mark(row, k, state)
		m.marks[row][k] = state
	}
}

func (m *miner) light(node int) {
	m.tree.MarkNode(node, "active")
	m.lit = append(m.lit, node)
}

// child is the child of a tree node under the key, made if it is new.
func (m *miner) child(node int, key string) int {
	if found, ok := m.children[node][key]; ok {
		return found
	}
	made := m.tree.AddNode(key)
	m.tree.AddEdge(node, made)
	m.children[node][key] = made
	m.children[made] = map[string]int{}
	return made
}

// route walks from the root to the leaf for these tokens, making nodes as needed.
func (m *miner) route(tokens []string) int {
	key := "len " + strconv.Itoa(len(tokens))
	if _, ok := m.children[m.root][key]; !ok && len(m.templates) > 0 {
		m.t.Note("The first line with " + strconv.Itoa(len(tokens)) +
			" tokens: it can only join a template of the same length")
	}
	node := m.child(m.root, key)
	m.light(node)
	for k := 0; k < m.depth && k < len(tokens); k++ {
		token := tokens[k]
		if hasDigit(token) {
			node = m.child(node, wildcard)
		} else {
			node = m.child(node, token)
		}
		m.light(node)
	}
	if _, ok := m.groups[node]; !ok {
		m.groups[node] = []int{}
	}
	return node
}

// add parses one line and returns the number of the template it joins.
func (m *miner) add(line string) int {
	for _, node := range m.lit {
		m.tree.MarkNode(node, "idle")
	}
	m.lit = nil
	tokens := split(line)
	n := len(tokens)
	m.showRow(lineRow, tokens)
	for k := 0; k < n; k++ {
		if k < m.depth {
			m.markCell(lineRow, k, "active")
		} else {
			m.markCell(lineRow, k, "idle")
		}
	}
	leaf := m.route(tokens)
	group := m.groups[leaf]
	if len(group) == 0 {
		m.showRow(templateRow, nil)
		m.showTemplate(-1)
		m.t.Set("similarity", "no template in this leaf yet")
	}
	best, bestSame, bestWildcards := -1, -1, -1
	for _, number := range group {
		template := m.templates[number]
		m.showRow(templateRow, template)
		m.showTemplate(number)
		for k := 0; k < len(template); k++ {
			if template[k] == wildcard {
				m.markCell(templateRow, k, "frontier")
			} else if template[k] == tokens[k] {
				m.markCell(templateRow, k, "done")
			} else {
				m.markCell(templateRow, k, "rejected")
			}
		}
		same, wildcards := similarity(template, tokens)
		m.t.Set("similarity", "T"+strconv.Itoa(number+1)+": "+strconv.Itoa(same)+"/"+strconv.Itoa(n)+" = "+
			strconv.Itoa(same*100/n)+"%")
		if same > bestSame || (same == bestSame && wildcards > bestWildcards) {
			best = number
			bestSame = same
			bestWildcards = wildcards
		}
	}
	if best >= 0 && bestSame*100 >= m.threshold*n {
		m.counts[best]++
		template := m.templates[best]
		changed := false
		for k := 0; k < len(template); k++ {
			if template[k] != wildcard && template[k] != tokens[k] {
				template[k] = wildcard
				changed = true
			}
		}
		if changed {
			m.showRow(templateRow, template)
			for k := 0; k < len(template); k++ {
				if template[k] == wildcard {
					m.markCell(templateRow, k, "frontier")
				}
			}
			m.t.Note("T" + strconv.Itoa(best+1) + " absorbs the line: the positions that differ become " + wildcard)
		}
	} else {
		if best >= 0 && !m.splitNoted {
			m.splitNoted = true
			m.t.Note("No template in this leaf reaches " + strconv.Itoa(m.threshold) + "%: the line starts a new one")
		}
		best = len(m.templates)
		m.templates = append(m.templates, slices.Clone(tokens))
		m.counts = append(m.counts, 1)
		m.groups[leaf] = append(group, best)
		node := m.tree.AddNode("T" + strconv.Itoa(best+1))
		m.tree.AddEdge(leaf, node)
		m.templateNode = append(m.templateNode, node)
	}
	m.showTemplate(best)
	m.tree.SetValue(m.templateNode[best], float64(m.counts[best]))
	m.light(m.templateNode[best])
	return best
}

// mine parses every line; return the template each line joined.
func mine(lines []string, depth, threshold int, t *algoviz.Tracer) []int {
	width := 0
	for _, line := range lines {
		width = max(width, len(split(line)))
	}
	m := newMiner(depth, threshold, width, t)
	t.Set("threshold", strconv.Itoa(threshold)+"%")
	joined := []int{}
	for k := 0; k < len(lines); k++ {
		t.Set("line", strconv.Itoa(k+1)+" of "+strconv.Itoa(len(lines))+": "+strings.Join(split(lines[k]), " "))
		joined = append(joined, m.add(lines[k]))
	}
	listing := t.SymbolList("templates")
	for k := 0; k < len(m.templates); k++ {
		listing.Append("T" + strconv.Itoa(k+1) + " (" + strconv.Itoa(m.counts[k]) + "): " +
			strings.Join(m.templates[k], " "))
	}
	t.Note(strconv.Itoa(len(lines)) + " lines, " + strconv.Itoa(len(m.templates)) + " templates at a threshold of " +
		strconv.Itoa(threshold) + "%")
	return joined
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Route")
	t.Legend("done", "Agrees")
	t.Legend("rejected", "Differs")
	t.Legend("frontier", "Wildcard")
	mine(input.Get("lines").Strs(), input.Get("depth").Int(), input.Get("threshold").Int(), t)
}
