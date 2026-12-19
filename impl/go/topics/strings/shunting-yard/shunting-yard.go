// Shunting-yard: turn an infix expression into postfix with a stack of operators, then evaluate the
// postfix with a stack of values.
package shuntingyard

import "algoviz"

// precedence says how tightly each operator binds. "(" binds least of all, so nothing is ever
// popped past it.
func precedence(symbol byte) int {
	switch symbol {
	case '(':
		return 0
	case '+', '-':
		return 1
	case '*':
		return 2
	default: // '^'
		return 3
	}
}

const rightAssociative = '^' // 2^3^2 is 2^(3^2); the others group to the left: 8-3-2 is (8-3)-2

func isDigit(c byte) bool {
	return c >= '0' && c <= '9'
}

// operatorStack is a linked stack of operators. Each node shows its operator and holds its
// precedence.
type operatorStack struct {
	nodes     *algoviz.Nodes
	top       *algoviz.Node
	symbols   []byte // the operators from bottom to top, untraced
	positions []int  // and where each stands in the expression
}

func newOperatorStack(t *algoviz.Tracer) *operatorStack {
	return &operatorStack{nodes: t.Nodes("operators", "list")}
}

func (s *operatorStack) isEmpty() bool {
	return s.top == nil
}

func (s *operatorStack) push(symbol byte, position int) {
	node := s.nodes.Create(precedence(symbol), string(symbol))
	if s.top != nil {
		node.SetNext(s.top)
	}
	s.top = node
	s.nodes.Pointer("top", node)
	s.symbols = append(s.symbols, symbol)
	s.positions = append(s.positions, position)
}

// pop takes the top operator off: its symbol and where it stands in the expression.
func (s *operatorStack) pop() (symbol byte, position int) {
	node := s.top
	s.top = node.Next()
	s.nodes.Pointer("top", s.top)
	s.nodes.Free(node)
	last := len(s.symbols) - 1
	symbol, position = s.symbols[last], s.positions[last]
	s.symbols = s.symbols[:last]
	s.positions = s.positions[:last]
	return symbol, position
}

func (s *operatorStack) topPrecedence() int {
	return s.top.Value()
}

// toPostfix reads the infix expression once, left to right. Numbers go straight to the output;
// operators wait on the stack.
//
// An operator waits until one that binds less tightly arrives, so everything popped before it binds
// at least as tightly and belongs in the output first.
func toPostfix(expression *algoviz.Text, t *algoviz.Tracer) *algoviz.Text {
	output := t.Text("output", "")
	output.Align(expression, 0)
	operators := newOperatorStack(t)

	popToOutput := func() {
		symbol, position := operators.pop()
		output.Append(string(symbol))
		expression.Mark(position, "done")
	}

	for i := 0; i < expression.Len(); i++ {
		expression.Pointer("i", i)
		token := expression.Get(i)
		if isDigit(token) {
			output.Append(string(token))
			expression.Mark(i, "done")
		} else if token == '(' {
			operators.push(token, i)
			expression.Mark(i, "frontier")
		} else if token == ')' {
			for operators.topPrecedence() != precedence('(') {
				popToOutput()
			}
			_, opening := operators.pop() // parentheses never reach the output
			expression.Mark(opening, "rejected")
			expression.Mark(i, "rejected")
		} else {
			mine := precedence(token)
			for !operators.isEmpty() {
				above := operators.topPrecedence()
				if above < mine || (above == mine && token == rightAssociative) {
					break
				}
				popToOutput()
			}
			operators.push(token, i)
			expression.Mark(i, "frontier")
		}
	}
	expression.Pointer("i", -1)
	for !operators.isEmpty() {
		popToOutput()
	}
	return output
}

func apply(op byte, a, b int) int {
	switch op {
	case '+':
		return a + b
	case '-':
		return a - b
	case '*':
		return a * b
	}
	power := 1 // '^': b is never negative
	for k := 0; k < b; k++ {
		power *= a
	}
	return power
}

// evaluate evaluates postfix with a stack of values: a number is pushed; an operator pops two and
// pushes the result.
func evaluate(postfix *algoviz.Text, t *algoviz.Tracer) int {
	values := t.Stack("values")
	for i := 0; i < postfix.Len(); i++ {
		postfix.Pointer("i", i)
		token := postfix.Get(i)
		if isDigit(token) {
			values.Push(int(token - '0'))
		} else {
			b := values.Pop() // the right operand is on top
			a := values.Pop()
			values.Push(apply(token, a, b))
		}
	}
	postfix.Pointer("i", -1)
	return values.Pop()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "On the stack")
	t.Legend("done", "In the output")
	t.Legend("rejected", "Dropped")
	expression := t.Text("expression", input.Get("expression").Str())
	t.Note("Precedence: ^ binds tightest, then *, then + and -. Equal operators group to the left, except ^")
	postfix := toPostfix(expression, t)
	t.Note("The postfix needs no parentheses and no precedence: evaluate it left to right with a stack of values")
	result := evaluate(postfix, t)
	t.Set("result", result)
}
