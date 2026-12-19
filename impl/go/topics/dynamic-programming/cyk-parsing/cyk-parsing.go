// CYK parsing: decide whether a grammar in Chomsky normal form derives a sentence, shortest pieces first.
package cykparsing

import (
	"slices"
	"strings"

	"algoviz"
)

// binary is a rule head -> left right, as indices into the nonterminals.
type binary struct{ head, left, right int }

// unary is a rule head -> terminal.
type unary struct {
	head     int
	terminal byte
}

// parser holds a grammar in Chomsky normal form. Every rule is either A -> B C (binary, as indices
// into the nonterminals) or A -> a (unary: a nonterminal index and one character). The first
// nonterminal is the start symbol.
type parser struct {
	t            *algoviz.Tracer
	nonterminals []string
	binary       []binary
	unary        []unary
	n            int
	derives      *algoviz.Grid
	words        *algoviz.Text
}

func newParser(t *algoviz.Tracer, nonterminals []string, binaryRules []binary, unaryRules []unary, sentence string) *parser {
	p := &parser{t: t, nonterminals: nonterminals, binary: binaryRules, unary: unaryRules, n: len(sentence)}
	// One row per nonterminal and one column per piece of the sentence, shortest pieces first.
	// A 1 in row A, column "aab" means that A derives "aab".
	var pieces []string
	for length := 1; length <= p.n; length++ {
		for start := 0; start+length <= p.n; start++ {
			pieces = append(pieces, sentence[start:start+length])
		}
	}
	p.derives = t.Table("derives", nonterminals, pieces)
	p.words = t.Text("sentence", sentence)
	return p
}

// column is the column of the piece that starts at start and is length characters long.
func (p *parser) column(start, length int) int {
	before := 0
	for shorter := 1; shorter < length; shorter++ {
		before += p.n - shorter + 1 // the number of pieces that are `shorter` long
	}
	return before + start
}

// parse fills the table and reports whether the start symbol derives the whole sentence.
func (p *parser) parse() bool {
	for start := 0; start < p.n; start++ {
		ch := p.words.Get(start)
		for _, rule := range p.unary {
			if rule.terminal == ch {
				p.derives.Set(rule.head, p.column(start, 1), 1)
			}
		}
	}

	for length := 2; length <= p.n; length++ {
		for start := 0; start+length <= p.n; start++ {
			piece := p.column(start, length)
			for split := 1; split < length; split++ { // the first `split` characters, then the rest
				p.words.Range("left", start, start+split-1)
				p.words.Range("right", start+split, start+length-1)
				first := p.column(start, split)
				rest := p.column(start+split, length-split)
				for _, rule := range p.binary {
					if p.derives.Value(rule.head, piece) == 0 && p.derives.Get(rule.left, first) == 1 &&
						p.derives.Get(rule.right, rest) == 1 {
						p.derives.Set(rule.head, piece, 1) // head -> left right fits this split
					}
				}
			}
		}
	}
	p.words.Range("left", 1, 0)
	p.words.Range("right", 1, 0)

	whole := p.column(0, p.n)
	if p.derives.Value(0, whole) == 0 {
		p.derives.Mark(0, whole, "rejected")
		p.t.Set("accepted", "no")
		return false
	}
	p.t.Set("accepted", "yes")
	tree := p.t.Nodes("parse tree", "tree")
	p.grow(tree, tree.Create(0, p.nonterminals[0]), 0, 0, p.n)
	return true
}

// grow hangs below node one way in which nonterminal head derives the piece, and marks the cells it uses.
func (p *parser) grow(tree *algoviz.Nodes, node *algoviz.Node, head, start, length int) {
	p.derives.Mark(head, p.column(start, length), "path")
	if length == 1 {
		node.SetChildren([]*algoviz.Node{tree.Create(0, string(p.words.Peek(start)))})
		return
	}
	for split := 1; split < length; split++ {
		first := p.column(start, split)
		rest := p.column(start+split, length-split)
		for _, rule := range p.binary {
			if rule.head == head && p.derives.Value(rule.left, first) == 1 &&
				p.derives.Value(rule.right, rest) == 1 {
				leftNode := tree.Create(0, p.nonterminals[rule.left])
				rightNode := tree.Create(0, p.nonterminals[rule.right])
				node.SetChildren([]*algoviz.Node{leftNode, rightNode})
				p.grow(tree, leftNode, rule.left, start, split)
				p.grow(tree, rightNode, rule.right, start+split, length-split)
				return
			}
		}
	}
}

// describe writes the grammar in one line, such as "S -> A B | B C; A -> a".
func describe(nonterminals []string, binaryRules []binary, unaryRules []unary) string {
	var lines []string
	for k := 0; k < len(nonterminals); k++ {
		var options []string
		for _, rule := range binaryRules {
			if rule.head == k {
				options = append(options, nonterminals[rule.left]+" "+nonterminals[rule.right])
			}
		}
		for _, rule := range unaryRules {
			if rule.head == k {
				options = append(options, string(rule.terminal))
			}
		}
		if len(options) > 0 {
			lines = append(lines, nonterminals[k]+" -> "+strings.Join(options, " | "))
		}
	}
	return strings.Join(lines, "; ")
}

// cyk tells whether the grammar derives the sentence. Rules come as names: ["S", "A", "B"] is
// S -> A B and ["A", "a"] is A -> a. The sentence has at least one character.
func cyk(nonterminals []string, binaryNames, unaryNames [][]string, sentence string, t *algoviz.Tracer) bool {
	var binaryRules []binary
	for _, rule := range binaryNames {
		binaryRules = append(binaryRules, binary{slices.Index(nonterminals, rule[0]),
			slices.Index(nonterminals, rule[1]), slices.Index(nonterminals, rule[2])})
	}
	var unaryRules []unary
	for _, rule := range unaryNames {
		unaryRules = append(unaryRules, unary{slices.Index(nonterminals, rule[0]), rule[1][0]})
	}
	t.Note("Grammar: " + describe(nonterminals, binaryRules, unaryRules))
	return newParser(t, nonterminals, binaryRules, unaryRules, sentence).parse()
}

func rules(list algoviz.JSON) [][]string {
	var out [][]string
	for _, rule := range list.Items() {
		out = append(out, rule.Strs())
	}
	return out
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	cyk(input.Get("nonterminals").Strs(), rules(input.Get("binary")), rules(input.Get("unary")),
		input.Get("sentence").Str(), t)
}
