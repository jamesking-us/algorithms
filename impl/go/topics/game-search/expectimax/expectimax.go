// Expectimax: the value of a game tree in which some moves are made by chance, not by an opponent.
package expectimax

import (
	"strconv"
	"strings"

	"algoviz"
)

const infinity = 1_000_000.0 // beyond any score in a tree

// gameTree holds the positions of a game tree, numbered in the order they are drawn: each parent before
// its children.
//
// levels says who moves at each depth: "max", "min" or "chance". Below the last level are the
// leaves, which hold the scores the game can end with.
type gameTree struct {
	kind   []string // who moves at each position; "leaf" where the game ends
	score  []int    // the score at each leaf (0 elsewhere)
	moves  [][]int  // the positions one move away, in input order
	levels []string
	x      []float64 // where each position is drawn
	y      []float64
	leaves int
}

func newGameTree(tree algoviz.JSON, levels []string) *gameTree {
	g := &gameTree{levels: levels}
	g.add(tree, 0)
	return g
}

func (g *gameTree) add(tree algoviz.JSON, depth int) int {
	position := len(g.kind)
	last := len(g.levels)
	if depth == last {
		g.kind = append(g.kind, "leaf")
		g.score = append(g.score, tree.Int())
	} else {
		g.kind = append(g.kind, g.levels[depth])
		g.score = append(g.score, 0)
	}
	g.moves = append(g.moves, nil)
	g.x = append(g.x, 0.0)
	g.y = append(g.y, 0.08+0.84*float64(depth)/float64(last))
	if depth == last {
		g.x[position] = float64(g.leaves) // leaves side by side; rescaled once all are counted
		g.leaves++
		return position
	}
	for _, subtree := range tree.Items() {
		move := g.add(subtree, depth+1)
		g.moves[position] = append(g.moves[position], move)
	}
	// A parent sits midway over its first and last child.
	mine := g.moves[position]
	g.x[position] = (g.x[mine[0]] + g.x[mine[len(mine)-1]]) / 2.0
	return position
}

func formatReal(x float64) string {
	return strconv.FormatFloat(x, 'g', -1, 64)
}

// drawing is the tree in the standard graph shape. Leaves are labelled with their scores, the others with
// who moves.
func (g *gameTree) drawing() algoviz.JSON {
	var nodes, edges []string
	for position := range g.kind {
		at := 0.05 + 0.9*(g.x[position]+0.5)/float64(g.leaves)
		label := g.kind[position]
		if label == "leaf" {
			label = strconv.Itoa(g.score[position])
		}
		nodes = append(nodes, "{\"label\": \""+label+"\", \"x\": "+formatReal(at)+", \"y\": "+formatReal(g.y[position])+"}")
		for _, move := range g.moves[position] {
			edges = append(edges, "["+strconv.Itoa(position)+", "+strconv.Itoa(move)+"]")
		}
	}
	return algoviz.MustParseJSON("{\"directed\": true, \"nodes\": [" + strings.Join(nodes, ", ") +
		"], \"edges\": [" + strings.Join(edges, ", ") + "]}")
}

// shown writes a value rounded to two decimals, without trailing zeros: 5.5, 4.33, 6.
func shown(value float64) string {
	var hundredths int
	if value < 0 {
		hundredths = int(-value*100.0 + 0.5)
	} else {
		hundredths = int(value*100.0 + 0.5)
	}
	sign := ""
	if value < 0 && hundredths > 0 {
		sign = "-"
	}
	whole := hundredths / 100
	rest := hundredths % 100
	if rest == 0 {
		return sign + strconv.Itoa(whole)
	}
	if rest%10 == 0 {
		return sign + strconv.Itoa(whole) + "." + strconv.Itoa(rest/10)
	}
	return sign + strconv.Itoa(whole) + "." + strconv.Itoa(rest/10) + strconv.Itoa(rest%10)
}

type search struct {
	game  *gameTree
	graph *algoviz.Graph
	table *algoviz.Grid // the value of each move at the root, filled in as it is found
	best  []int         // the move chosen at each max or min position
}

func newSearch(game *gameTree, graph *algoviz.Graph, table *algoviz.Grid) *search {
	s := &search{game: game, graph: graph, table: table, best: make([]int, len(game.kind))}
	for i := range s.best {
		s.best[i] = -1
	}
	return s
}

// value is the score expected from here when Max and Min choose their best moves and chance moves are
// fair dice.
func (s *search) value(position int) float64 {
	s.graph.MarkNode(position, "active")
	kind := s.game.kind[position]
	var value float64
	switch kind {
	case "leaf":
		value = float64(s.game.score[position])
	case "chance":
		total := 0.0
		for outcome := range s.graph.Neighbors(position) {
			total += s.value(outcome)
		}
		// Every outcome is equally likely, so the expected score is the average.
		value = total / float64(len(s.game.moves[position]))
	default:
		value = infinity
		if kind == "max" {
			value = -infinity
		}
		k := 0
		for move := range s.graph.Neighbors(position) {
			reply := s.value(move)
			if position == 0 {
				s.table.SetReal(k, 0, reply)
			}
			if (kind == "max" && reply > value) || (kind != "max" && reply < value) {
				value = reply
				s.best[position] = k
			}
			k++
		}
	}
	if kind != "leaf" {
		s.graph.SetValue(position, value)
	}
	s.graph.MarkNode(position, "visited")
	return value
}

// worstCase is minimax on the same tree: every chance move is assumed to go as badly for Max as it can.
func worstCase(game *gameTree, position int) float64 {
	kind := game.kind[position]
	if kind == "leaf" {
		return float64(game.score[position])
	}
	value := -infinity
	if kind != "max" {
		value = infinity
	}
	for _, move := range game.moves[position] {
		reply := worstCase(game, move)
		if (kind == "max" && reply > value) || (kind != "max" && reply < value) {
			value = reply
		}
	}
	return value
}

func chanceLabel(outcomes int) string {
	return "1/" + strconv.Itoa(outcomes)
}

// solve evaluates the tree with Max to move at the root, by expectimax and, for comparison, by minimax.
// Returns the expectimax value and move, then the minimax value and move.
func solve(tree algoviz.JSON, levels []string, t *algoviz.Tracer) (float64, int, float64, int) {
	game := newGameTree(tree, levels)
	graph := t.Graph("tree", game.drawing())
	for position := range game.kind {
		if game.kind[position] == "chance" {
			for _, outcome := range game.moves[position] {
				graph.LabelEdge(position, outcome, chanceLabel(len(game.moves[position])))
			}
		}
	}
	rootMoves := game.moves[0]
	var labels []string
	for k := range rootMoves {
		labels = append(labels, "move "+strconv.Itoa(k+1))
	}
	table := t.Table("root moves", labels, []string{"expectimax", "minimax"})

	s := newSearch(game, graph, table)
	expected := s.value(0)
	choice := s.best[0]

	// The same tree under minimax: the chance outcomes are treated as an opponent's choices.
	cautious := 0
	sure := -infinity
	for k := range rootMoves {
		guaranteed := worstCase(game, rootMoves[k])
		table.SetReal(k, 1, guaranteed)
		if guaranteed > sure {
			sure = guaranteed
			cautious = k
		}
	}

	table.Mark(choice, 0, "path")
	table.Mark(cautious, 1, "path")
	graph.MarkNode(0, "path")
	graph.MarkEdge(0, rootMoves[choice], "path")
	graph.MarkNode(rootMoves[choice], "path")
	if choice == cautious {
		t.Note("Both agree on move " + strconv.Itoa(choice+1) + ": it has the best average, " + shown(expected) +
			", and the best guaranteed score, " + shown(sure))
	} else {
		t.Note("Expectimax plays move " + strconv.Itoa(choice+1) + " for an average of " + shown(expected) +
			". Minimax, which expects the worst from every roll, would play move " + strconv.Itoa(cautious+1) +
			" for a sure " + shown(sure))
	}
	return expected, choice, sure, cautious
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("tree"), input.Get("levels").Strs(), t)
}
