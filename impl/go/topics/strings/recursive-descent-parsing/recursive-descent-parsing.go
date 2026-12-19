// Recursive descent: one function per rule of the grammar, each calling the others, build the parse
// tree of an expression.
package recursivedescentparsing

import (
	"strconv"

	"algoviz"
)

// parseError: the input does not follow the grammar.
type parseError struct {
	message string
}

// parser parses and evaluates expressions of single digits, +, -, * and parentheses.
//
//	expr   = term { ("+" | "-") term }
//	term   = factor { "*" factor }
//	factor = digit | "(" expr ")"
//
// Each rule is a method. A call of a method adds a node for its rule under the node of the rule
// that called it, so the tree grows as the calls go deeper.
type parser struct {
	text    *algoviz.Text
	t       *algoviz.Tracer
	tree    *algoviz.Nodes
	pos     int
	pending []*algoviz.Node // the nodes of the rules still running, innermost last
}

func newParser(text *algoviz.Text, t *algoviz.Tracer) *parser {
	return &parser{text: text, t: t, tree: t.Nodes("parse tree", "tree")}
}

// peek is the next character, or 0 at the end of the input.
func (p *parser) peek() byte {
	if p.pos < p.text.Len() {
		return p.text.Get(p.pos)
	}
	return 0
}

// add makes a new node, hung under parent after its other children.
func (p *parser) add(parent *algoviz.Node, label string) *algoviz.Node {
	node := p.tree.Create(0, label)
	if parent != nil {
		children := parent.Children()
		children = append(children, node)
		parent.SetChildren(children)
	}
	return node
}

func (p *parser) open(rule string, parent *algoviz.Node) *algoviz.Node {
	p.t.Enter(rule, "pos", p.pos)
	node := p.add(parent, rule)
	node.Mark("active")
	p.pending = append(p.pending, node)
	return node
}

func (p *parser) close(node *algoviz.Node, value int) {
	node.Note("=" + strconv.Itoa(value))
	node.Mark("done")
	p.pending = p.pending[:len(p.pending)-1]
	p.t.Exit()
}

// take consumes the next character, which the caller has checked, as a leaf of the tree.
func (p *parser) take(parent *algoviz.Node) byte {
	symbol := p.text.Peek(p.pos)
	leaf := p.add(parent, string(symbol))
	leaf.Mark("done")
	p.text.Mark(p.pos, "done")
	p.pos++
	p.text.Pointer("pos", p.pos)
	return symbol
}

func (p *parser) fail(expected string) parseError {
	if p.pos < p.text.Len() {
		p.text.Mark(p.pos, "rejected")
	}
	p.t.Note("Syntax error at position " + strconv.Itoa(p.pos) + ": expected " + expected)
	return parseError{"expected " + expected + " at position " + strconv.Itoa(p.pos)}
}

// parse returns the value of the whole input. It panics with a parseError if it is not an
// expression.
func (p *parser) parse() int {
	p.text.Pointer("pos", 0)
	value := p.expr(nil)
	if p.pos < p.text.Len() {
		panic(p.fail("an operator or the end"))
	}
	return value
}

// abandon: after an error, the rules still running fail too, innermost first.
func (p *parser) abandon() {
	for len(p.pending) > 0 {
		last := len(p.pending) - 1
		node := p.pending[last]
		p.pending = p.pending[:last]
		node.Mark("rejected")
		p.t.Exit()
	}
}

func (p *parser) expr(parent *algoviz.Node) int {
	node := p.open("expr", parent)
	value := p.term(node)
	for ahead := p.peek(); ahead == '+' || ahead == '-'; ahead = p.peek() {
		op := p.take(node)
		right := p.term(node)
		if op == '+' {
			value = value + right
		} else {
			value = value - right
		}
	}
	p.close(node, value)
	return value
}

func (p *parser) term(parent *algoviz.Node) int {
	node := p.open("term", parent)
	value := p.factor(node)
	for p.peek() == '*' {
		p.take(node)
		value *= p.factor(node)
	}
	p.close(node, value)
	return value
}

func (p *parser) factor(parent *algoviz.Node) int {
	node := p.open("factor", parent)
	ahead := p.peek()
	var value int
	if ahead == '(' {
		p.take(node)
		value = p.expr(node)
		if p.peek() != ')' {
			panic(p.fail(")"))
		}
		p.take(node)
	} else if ahead >= '0' && ahead <= '9' {
		value = int(p.take(node) - '0')
	} else {
		panic(p.fail("a digit or ("))
	}
	p.close(node, value)
	return value
}

// tryParse parses the input, and on a syntax error abandons the rules still running and reports
// false.
func tryParse(p *parser) (value int, ok bool) {
	defer func() {
		if r := recover(); r != nil {
			if _, isParseError := r.(parseError); !isParseError {
				panic(r)
			}
			p.abandon()
			ok = false
		}
	}()
	return p.parse(), true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Being parsed")
	t.Legend("done", "Parsed")
	t.Legend("rejected", "Failed")
	text := t.Text("input", input.Get("expression").Str())
	p := newParser(text, t)
	value, ok := tryParse(p)
	if !ok {
		return
	}
	t.Set("value", value)
}
