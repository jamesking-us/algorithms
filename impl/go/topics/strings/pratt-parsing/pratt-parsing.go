// Pratt parsing: one loop parses every operator. Each operator has a left and a right binding
// power; the loop keeps extending the expression on its left while the next operator binds at
// least as tightly as the caller asked for. The tree is then compiled to the bytecode of a stack
// machine, which runs it.
//
// Expressions hold whole numbers, + - * ^, prefix minus, parentheses and calls of max, min and abs.
package prattparsing

import (
	"slices"
	"strconv"

	"algoviz"
)

const colLeft, colRight = 0, 1 // the columns of the binding power table

var rows = []string{"+ -", "*", "^", "prefix -", "call ("}

const rowAdd, rowMul, rowPow, rowPrefix, rowCall = 0, 1, 2, 3, 4

var powerTable = [][2]int{{10, 11}, {20, 21}, {31, 30}, {0, 25}, {40, 0}} // ^ binds right to left: its right power is lower

func opcode(op string) string {
	switch op {
	case "+":
		return "add"
	case "-":
		return "sub"
	case "*":
		return "mul"
	default:
		return "pow"
	}
}

func isDigit(ch byte) bool {
	return ch >= '0' && ch <= '9'
}

func isLetter(ch byte) bool {
	return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')
}

// token is a token of the source and where it starts and ends (inclusive).
type token struct {
	text       string
	start, end int
}

// tokenize returns the tokens of the source, each with where it starts and ends (inclusive).
func tokenize(source string) []token {
	var tokens []token
	i := 0
	for i < len(source) {
		start := i
		if source[i] == ' ' {
			i++
			continue
		}
		if isDigit(source[i]) {
			for i < len(source) && isDigit(source[i]) {
				i++
			}
		} else if isLetter(source[i]) {
			for i < len(source) && isLetter(source[i]) {
				i++
			}
		} else {
			i++
		}
		tokens = append(tokens, token{source[start:i], start, i - 1})
	}
	return tokens
}

// parser parses the tokens into a tree of nodes, reading binding powers from the table.
type parser struct {
	text   *algoviz.Text
	powers *algoviz.Grid
	t      *algoviz.Tracer
	tokens []token
	next   int
	tree   *algoviz.Nodes
	kinds  map[int]string // what each node of the tree stands for, by node id
	labels map[int]string // and the text it shows
}

func newParser(text *algoviz.Text, powers *algoviz.Grid, t *algoviz.Tracer) *parser {
	return &parser{text: text, powers: powers, t: t, tokens: tokenize(text.String()),
		tree: t.Nodes("tree", "tree"), kinds: map[int]string{}, labels: map[int]string{}}
}

func (p *parser) peek() string {
	if p.next < len(p.tokens) {
		return p.tokens[p.next].text
	}
	return ""
}

// take consumes the next token and shows it consumed.
func (p *parser) take() string {
	tk := p.tokens[p.next]
	p.next++
	p.text.Range("token", tk.start, tk.end)
	for i := tk.start; i <= tk.end; i++ {
		p.text.Mark(i, "done")
	}
	return tk.text
}

func (p *parser) expect(tk string) {
	if p.peek() != tk {
		panic("expected " + tk + " at token " + strconv.Itoa(p.next))
	}
	p.take()
}

func (p *parser) node(kind, label string, value int, children []*algoviz.Node) *algoviz.Node {
	made := p.tree.Create(value, label)
	p.kinds[made.ID()] = kind
	p.labels[made.ID()] = label
	if len(children) > 0 {
		made.SetChildren(children)
	}
	return made
}

// expression parses an expression whose operators all bind at least minPower tightly to their
// left.
func (p *parser) expression(minPower int) *algoviz.Node {
	p.t.Enter("expression", "min_power", minPower)
	tk := p.take()
	// The token that starts an expression: a number, a name, a prefix minus or an opening parenthesis.
	var left *algoviz.Node
	if isDigit(tk[0]) {
		value, _ := strconv.Atoi(tk)
		left = p.node("number", tk, value, nil)
	} else if isLetter(tk[0]) {
		left = p.node("name", tk, 0, nil)
	} else if tk == "-" {
		power := p.powers.Get(rowPrefix, colRight)
		negation := p.node("neg", "neg", 0, nil)
		operand := p.expression(power)
		negation.SetChildren([]*algoviz.Node{operand})
		left = negation
	} else if tk == "(" {
		left = p.expression(0)
		p.expect(")")
	} else {
		panic("unexpected " + tk)
	}
	// Operators that follow: each takes what is on its left if it binds tightly enough.
	for slices.Contains([]string{"+", "-", "*", "^", "("}, p.peek()) {
		op := p.peek()
		var row int
		switch op {
		case "(":
			row = rowCall
		case "+", "-":
			row = rowAdd
		case "*":
			row = rowMul
		default:
			row = rowPow
		}
		power := p.powers.Get(row, colLeft)
		if power < minPower {
			// The operator waiting in the caller binds more tightly: it takes `left`.
			p.t.Note(op + " binds with " + strconv.Itoa(power) + " < " + strconv.Itoa(minPower) +
				": return, and the operator before takes the operand")
			break
		}
		p.take()
		if op == "(" {
			call := p.node("call", p.labels[left.ID()]+"()", 0, []*algoviz.Node{left})
			arguments := []*algoviz.Node{left}
			if p.peek() != ")" {
				arguments = append(arguments, p.expression(0))
				call.SetChildren(arguments)
				for p.peek() == "," {
					p.take()
					arguments = append(arguments, p.expression(0))
					call.SetChildren(arguments)
				}
			}
			p.expect(")")
			left = call
		} else {
			rightPower := p.powers.Get(row, colRight)
			binary := p.node("binary", op, 0, []*algoviz.Node{left})
			right := p.expression(rightPower)
			binary.SetChildren([]*algoviz.Node{left, right})
			left = binary
		}
	}
	p.t.Exit()
	return left
}

func (p *parser) parse() *algoviz.Node {
	root := p.expression(0)
	if p.next < len(p.tokens) {
		panic("unexpected " + p.peek() + " after the expression")
	}
	p.text.Range("token", 1, 0)
	return root
}

// instruction is one instruction of the stack machine.
type instruction struct {
	op       string
	argument int
}

// compileTree compiles in post-order: the code of the operands, then the instruction that combines
// them.
func compileTree(node *algoviz.Node, p *parser, code *algoviz.Grid, program *[]instruction) {
	kind := p.kinds[node.ID()]
	children := node.Children()
	switch kind {
	case "number":
		emit(code, program, "push", node.Peek())
	case "neg":
		compileTree(children[0], p, code, program)
		emit(code, program, "neg", 0)
	case "binary":
		compileTree(children[0], p, code, program)
		compileTree(children[1], p, code, program)
		emit(code, program, opcode(p.labels[node.ID()]), 0)
	case "call":
		for i := 1; i < len(children); i++ {
			compileTree(children[i], p, code, program)
		}
		children[0].Mark("path") // the name of the function, compiled into the call instruction
		emit(code, program, p.labels[children[0].ID()], len(children)-1)
	default:
		panic(p.labels[node.ID()] + " is not called")
	}
	node.Mark("path")
}

// emit appends an instruction: its operation and, for push and calls, its argument.
func emit(code *algoviz.Grid, program *[]instruction, op string, argument int) {
	row := code.AddRow(strconv.Itoa(len(*program)))
	code.SetText(row, 0, op)
	if slices.Contains([]string{"push", "max", "min", "abs"}, op) {
		code.Set(row, 1, argument)
	}
	*program = append(*program, instruction{op, argument})
}

func power(base, exponent int) int {
	result := 1
	for k := 0; k < exponent; k++ {
		result *= base
	}
	return result
}

// execute runs the bytecode: every instruction takes its operands off the stack and pushes its
// result.
func execute(code *algoviz.Grid, program []instruction, t *algoviz.Tracer) int {
	stack := t.Stack("stack")
	for pc := 0; pc < len(program); pc++ {
		if pc > 0 {
			code.Mark(pc-1, 0, "done")
		}
		code.Mark(pc, 0, "active")
		op := program[pc].op
		argument := program[pc].argument
		switch op {
		case "push":
			stack.Push(argument)
		case "neg":
			stack.Push(-stack.Pop())
		case "max", "min", "abs":
			best := stack.Pop()
			for k := 0; k < argument-1; k++ {
				value := stack.Pop()
				if (op == "max" && value > best) || (op == "min" && value < best) {
					best = value
				}
			}
			if op == "abs" && best < 0 {
				best = -best
			}
			stack.Push(best)
		default:
			b := stack.Pop() // the right operand is on top
			a := stack.Pop()
			switch op {
			case "add":
				stack.Push(a + b)
			case "sub":
				stack.Push(a - b)
			case "mul":
				stack.Push(a * b)
			default:
				stack.Push(power(a, b))
			}
		}
	}
	code.Mark(len(program)-1, 0, "done")
	return stack.Pop()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Read")
	t.Legend("path", "Compiled")
	powers := t.Table("binding powers", rows, []string{"left", "right"})
	for row := 0; row < len(rows); row++ {
		if row == rowPrefix {
			powers.SetText(row, colLeft, "-")
		} else {
			powers.Set(row, colLeft, powerTable[row][0])
		}
		if row == rowCall {
			powers.SetText(row, colRight, "-")
		} else {
			powers.Set(row, colRight, powerTable[row][1])
		}
	}
	text := t.Text("source", input.Get("expression").Str())
	p := newParser(text, powers, t)
	root := p.parse()
	t.Note("Compile the tree in post-order: operands first, then the operation that uses them")
	code := t.Table("bytecode", []string{}, []string{"op", "arg"})
	var program []instruction
	compileTree(root, p, code, &program)
	result := execute(code, program, t)
	t.Set("result", result)
}
