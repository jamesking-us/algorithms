// Type inference by unification: give every part of an expression a type variable, write down the
// equations the expression's shape demands between them, and solve the equations one at a time by
// building up a substitution.
package typeinference

import (
	"strconv"

	"algoviz"
)

// typ is a type: a variable t0, t1, ..., a base type (int or bool), or a function type left -> right.
type typ interface{ isType() }

type variable struct{ number int }

type base struct{ name string }

type function struct{ left, right typ }

func (variable) isType() {}
func (base) isType()     {}
func (function) isType() {}

var intType typ = base{"int"}
var boolType typ = base{"bool"}

// show is a type as text; a function type on the left of an arrow gets brackets.
func show(ty typ) string {
	switch v := ty.(type) {
	case variable:
		return "t" + strconv.Itoa(v.number)
	case base:
		return v.name
	}
	fn := ty.(function)
	left := show(fn.left)
	if _, ok := fn.left.(function); ok {
		left = "(" + left + ")"
	}
	return left + " -> " + show(fn.right)
}

// part is a part of the expression: its node in the picture, what the node says and its type.
type part struct {
	view  *algoviz.Node
	label string
	ty    typ
}

// inference is the equations collected from an expression and the substitution that solves them so far.
type inference struct {
	t            *algoviz.Tracer
	left         []typ // equation k says left[k] = right[k]
	right        []typ
	origin       []*algoviz.Node // the part each equation came from
	binding      []typ           // what variable v stands for, once known
	parts        []part          // every part of the expression, in the order met
	tree         *algoviz.Nodes
	equations    *algoviz.Grid
	substitution *algoviz.Grid
}

func newInference(t *algoviz.Tracer) *inference {
	in := &inference{t: t}
	in.tree = t.Nodes("expression", "tree")
	in.equations = t.Table("equations", []string{}, []string{"number"})
	in.substitution = t.Table("substitution", []string{}, []string{"from equation"})
	return in
}

// fresh is a type variable not used before.
func (in *inference) fresh() typ {
	in.binding = append(in.binding, nil)
	return variable{len(in.binding) - 1}
}

// require adds the equation left = right to the list.
func (in *inference) require(left, right typ, origin *algoviz.Node) {
	in.left = append(in.left, left)
	in.right = append(in.right, right)
	in.origin = append(in.origin, origin)
	row := in.equations.AddRow(show(left) + " = " + show(right))
	in.equations.Set(row, 0, row+1)
}

// node is a node of the expression tree and the type variable that stands for its type.
func (in *inference) node(label string) part {
	view := in.tree.Create(0, label)
	ty := in.fresh()
	view.Note(show(ty))
	p := part{view, label, ty}
	in.parts = append(in.parts, p)
	return p
}

// generate walks the expression, giving each part a type variable and writing down what its shape
// demands. `names` and `types` are the variables in scope, innermost last. Returns the part's node and
// type.
func (in *inference) generate(expression algoviz.JSON, names []string, types []typ) part {
	kind := expression.At(0).Str()
	switch kind {
	case "int":
		p := in.node(strconv.Itoa(expression.At(1).Int()))
		in.require(p.ty, intType, p.view)
		return p
	case "true", "false":
		p := in.node(kind)
		in.require(p.ty, boolType, p.view)
		return p
	case "var":
		name := expression.At(1).Str()
		p := in.node(name)
		position := len(names) - 1
		for position >= 0 && names[position] != name {
			position--
		}
		if position < 0 {
			panic(name + " is not defined")
		}
		in.require(p.ty, types[position], p.view)
		return p
	case "fun": // fun x. body
		name := expression.At(1).Str()
		p := in.node("fun " + name)
		parameter := in.fresh()
		body := in.generate(expression.At(2), append(names, name), append(types, parameter))
		p.view.SetChild("0", body.view)
		in.require(p.ty, function{parameter, body.ty}, p.view)
		return p
	case "app": // f x
		p := in.node("apply")
		callee := in.generate(expression.At(1), names, types)
		p.view.SetChild("0", callee.view)
		argument := in.generate(expression.At(2), names, types)
		p.view.SetChild("1", argument.view)
		in.require(callee.ty, function{argument.ty, p.ty}, p.view)
		return p
	case "add": // a + b
		p := in.node("+")
		first := in.generate(expression.At(1), names, types)
		p.view.SetChild("0", first.view)
		second := in.generate(expression.At(2), names, types)
		p.view.SetChild("1", second.view)
		in.require(first.ty, intType, p.view)
		in.require(second.ty, intType, p.view)
		in.require(p.ty, intType, p.view)
		return p
	case "if": // if c then a else b
		p := in.node("if")
		condition := in.generate(expression.At(1), names, types)
		p.view.SetChild("0", condition.view)
		then := in.generate(expression.At(2), names, types)
		p.view.SetChild("1", then.view)
		otherwise := in.generate(expression.At(3), names, types)
		p.view.SetChild("2", otherwise.view)
		in.require(condition.ty, boolType, p.view)
		in.require(then.ty, otherwise.ty, p.view)
		in.require(p.ty, then.ty, p.view)
		return p
	default:
		panic("unknown kind of expression: " + kind)
	}
}

// resolve follows the substitution from a variable to what it stands for, as far as it is known.
func (in *inference) resolve(ty typ) typ {
	for {
		v, ok := ty.(variable)
		if !ok || in.binding[v.number] == nil {
			return ty
		}
		ty = in.binding[v.number]
	}
}

// occurs tells whether a variable appears anywhere inside a type, once the substitution is applied.
func (in *inference) occurs(v int, ty typ) bool {
	switch resolved := in.resolve(ty).(type) {
	case variable:
		return resolved.number == v
	case function:
		return in.occurs(v, resolved.left) || in.occurs(v, resolved.right)
	}
	return false
}

// apply is a type with every solved variable replaced by what it stands for, all the way down.
func (in *inference) apply(ty typ) typ {
	resolved := in.resolve(ty)
	if fn, ok := resolved.(function); ok {
		return function{in.apply(fn.left), in.apply(fn.right)}
	}
	return resolved
}

// bind extends the substitution: from now on the variable stands for the type.
func (in *inference) bind(v int, ty typ, equation int) {
	in.binding[v] = ty
	row := in.substitution.AddRow("t" + strconv.Itoa(v) + " := " + show(ty))
	in.substitution.Set(row, 0, equation+1)
}

// solve unifies the two sides of each equation in turn; equations between function types add two more.
// Returns "" when every equation holds, or a description of the first one that cannot.
func (in *inference) solve() string {
	k := 0
	for k < len(in.left) {
		in.equations.Mark(k, 0, "active")
		a := in.resolve(in.left[k])
		b := in.resolve(in.right[k])
		in.t.Set("unify", show(a)+" with "+show(b))
		problem := ""
		x, aIsVar := a.(variable)
		y, bIsVar := b.(variable)
		f, aIsFn := a.(function)
		g, bIsFn := b.(function)
		switch {
		case aIsVar && bIsVar && x.number == y.number:
			// the two sides are already the same variable
		case aIsVar:
			if in.occurs(x.number, b) {
				problem = show(a) + " = " + show(in.apply(b)) + " would make " + show(a) + " contain itself"
			} else {
				in.bind(x.number, b, k)
			}
		case bIsVar:
			if in.occurs(y.number, a) {
				problem = show(b) + " = " + show(in.apply(a)) + " would make " + show(b) + " contain itself"
			} else {
				in.bind(y.number, a, k)
			}
		case aIsFn && bIsFn:
			in.require(f.left, g.left, in.origin[k])
			in.require(f.right, g.right, in.origin[k])
		case a != b:
			problem = show(a) + " cannot equal " + show(b)
		}
		if problem != "" {
			in.equations.Mark(k, 0, "rejected")
			in.origin[k].Mark("rejected")
			return "equation " + strconv.Itoa(k+1) + " cannot hold: " + problem
		}
		in.equations.Mark(k, 0, "visited")
		k++
	}
	in.t.Set("unify", nil)
	return ""
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Cannot hold")
	t.Legend("visited", "Solved")
	t.Legend("done", "Typed")
	t.Note("Expression: " + input.Get("text").Str())
	in := newInference(t)
	whole := in.generate(input.Get("expression"), nil, nil)
	problem := in.solve()
	if problem != "" {
		t.Note("Type error, " + problem)
		return
	}
	for _, p := range in.parts {
		p.view.Mark("done")
		t.Note(show(p.ty) + " = " + show(in.apply(p.ty)) + ", the type of " + p.label)
	}
	t.Note("The expression has type " + show(in.apply(whole.ty)))
}
