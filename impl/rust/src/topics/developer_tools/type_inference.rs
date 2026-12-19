//! Type inference by unification: give every part of an expression a type variable, write down the
//! equations the expression's shape demands between them, and solve the equations one at a time by
//! building up a substitution.

use std::rc::Rc;

use algoviz::prelude::*;

/// A type: a variable t0, t1, ..., a base type (int or bool), or a function type left -> right.
enum Type {
    Var(usize),
    Base(&'static str),
    Fun(TypePtr, TypePtr),
}

type TypePtr = Rc<Type>;

fn int_type() -> TypePtr {
    Rc::new(Type::Base("int"))
}

fn bool_type() -> TypePtr {
    Rc::new(Type::Base("bool"))
}

fn variable(number: usize) -> TypePtr {
    Rc::new(Type::Var(number))
}

fn function(left: TypePtr, right: TypePtr) -> TypePtr {
    Rc::new(Type::Fun(left, right))
}

/// A type as text; a function type on the left of an arrow gets brackets.
fn show(ty: &TypePtr) -> String {
    match &**ty {
        Type::Var(number) => format!("t{number}"),
        Type::Base(name) => name.to_string(),
        Type::Fun(left, right) => {
            let mut l = show(left);
            if matches!(**left, Type::Fun(..)) {
                l = format!("({l})");
            }
            format!("{l} -> {}", show(right))
        }
    }
}

/// A part of the expression: its node in the picture, what the node says and its type.
#[derive(Clone)]
struct Part {
    view: Node,
    label: String,
    ty: TypePtr,
}

/// The equations collected from an expression and the substitution that solves them so far.
struct Inference {
    t: Tracer,
    left: Vec<TypePtr>, // equation k says left[k] = right[k]
    right: Vec<TypePtr>,
    origin: Vec<Node>,             // the part of the expression each equation came from
    binding: Vec<Option<TypePtr>>, // binding[v] is what variable v stands for, once known
    parts: Vec<Part>,              // every part of the expression, in the order they were met
    tree: TracedNodes,
    equations: TracedGrid,
    substitution: TracedGrid,
}

impl Inference {
    fn new(t: &Tracer) -> Inference {
        let tree = t.nodes("expression", "tree");
        let equations = t.table("equations", NO_LABELS, &["number"]);
        let substitution = t.table("substitution", NO_LABELS, &["from equation"]);
        Inference {
            t: t.clone(),
            left: Vec::new(),
            right: Vec::new(),
            origin: Vec::new(),
            binding: Vec::new(),
            parts: Vec::new(),
            tree,
            equations,
            substitution,
        }
    }

    /// Walk the expression, giving each part a type variable and writing down what its shape demands.
    /// `names` and `types` are the variables in scope, innermost last. Returns the part's node and type.
    fn generate(&mut self, expression: &Json, names: &mut Vec<String>, types: &mut Vec<TypePtr>) -> Part {
        let kind = expression[0].as_str();
        if kind == "int" {
            let part = self.node(&expression[1].as_i64().to_string());
            self.require(&part.ty, &int_type(), part.view);
            return part;
        }
        if kind == "true" || kind == "false" {
            let part = self.node(kind);
            self.require(&part.ty, &bool_type(), part.view);
            return part;
        }
        if kind == "var" {
            let name = expression[1].as_str();
            let part = self.node(name);
            let Some(position) = names.iter().rposition(|n| n == name) else {
                panic!("{name} is not defined");
            };
            let bound = types[position].clone();
            self.require(&part.ty, &bound, part.view);
            return part;
        }
        if kind == "fun" {
            // fun x. body
            let part = self.node(&format!("fun {}", expression[1].as_str()));
            let parameter = self.fresh();
            names.push(expression[1].as_str().to_string());
            types.push(parameter.clone());
            let body = self.generate(&expression[2], names, types);
            names.pop();
            types.pop();
            self.tree.set_child(part.view, "0", body.view);
            self.require(&part.ty, &function(parameter, body.ty.clone()), part.view);
            return part;
        }
        if kind == "app" {
            // f x
            let part = self.node("apply");
            let callee = self.generate(&expression[1], names, types);
            self.tree.set_child(part.view, "0", callee.view);
            let argument = self.generate(&expression[2], names, types);
            self.tree.set_child(part.view, "1", argument.view);
            self.require(&callee.ty, &function(argument.ty.clone(), part.ty.clone()), part.view);
            return part;
        }
        if kind == "add" {
            // a + b
            let part = self.node("+");
            let first = self.generate(&expression[1], names, types);
            self.tree.set_child(part.view, "0", first.view);
            let second = self.generate(&expression[2], names, types);
            self.tree.set_child(part.view, "1", second.view);
            self.require(&first.ty, &int_type(), part.view);
            self.require(&second.ty, &int_type(), part.view);
            self.require(&part.ty, &int_type(), part.view);
            return part;
        }
        if kind == "if" {
            // if c then a else b
            let part = self.node("if");
            let condition = self.generate(&expression[1], names, types);
            self.tree.set_child(part.view, "0", condition.view);
            let then = self.generate(&expression[2], names, types);
            self.tree.set_child(part.view, "1", then.view);
            let otherwise = self.generate(&expression[3], names, types);
            self.tree.set_child(part.view, "2", otherwise.view);
            self.require(&condition.ty, &bool_type(), part.view);
            self.require(&then.ty, &otherwise.ty, part.view);
            self.require(&part.ty, &then.ty, part.view);
            return part;
        }
        panic!("unknown kind of expression: {kind}");
    }

    /// A type with every solved variable replaced by what it stands for, all the way down.
    fn apply(&self, ty: &TypePtr) -> TypePtr {
        let ty = self.resolve(ty);
        if let Type::Fun(left, right) = &*ty {
            return function(self.apply(left), self.apply(right));
        }
        ty
    }

    /// Unify the two sides of each equation in turn; equations between function types add two more.
    /// Returns "" when every equation holds, or a description of the first one that cannot.
    fn solve(&mut self) -> String {
        let mut k = 0;
        while k < self.left.len() {
            self.equations.mark(k, 0, "active");
            let left = self.resolve(&self.left[k]);
            let right = self.resolve(&self.right[k]);
            self.t.set("unify", format!("{} with {}", show(&left), show(&right)));
            let mut problem = String::new();
            match (&*left, &*right) {
                (Type::Var(a), Type::Var(b)) if a == b => {
                    // the two sides are already the same variable
                }
                (Type::Var(a), _) => {
                    if self.occurs(*a, &right) {
                        problem = format!(
                            "{} = {} would make {} contain itself",
                            show(&left),
                            show(&self.apply(&right)),
                            show(&left)
                        );
                    } else {
                        self.bind(*a, &right, k);
                    }
                }
                (_, Type::Var(b)) => {
                    if self.occurs(*b, &left) {
                        problem = format!(
                            "{} = {} would make {} contain itself",
                            show(&right),
                            show(&self.apply(&left)),
                            show(&right)
                        );
                    } else {
                        self.bind(*b, &left, k);
                    }
                }
                (Type::Fun(l1, r1), Type::Fun(l2, r2)) => {
                    let origin = self.origin[k];
                    self.require(l1, l2, origin);
                    self.require(r1, r2, origin);
                }
                (Type::Base(a), Type::Base(b)) => {
                    if a != b {
                        problem = format!("{} cannot equal {}", show(&left), show(&right));
                    }
                }
                _ => {
                    problem = format!("{} cannot equal {}", show(&left), show(&right));
                }
            }
            if !problem.is_empty() {
                self.equations.mark(k, 0, "rejected");
                self.tree.mark(self.origin[k], "rejected");
                return format!("equation {} cannot hold: {problem}", k + 1);
            }
            self.equations.mark(k, 0, "visited");
            k += 1;
        }
        self.t.set("unify", Json::Null);
        String::new()
    }

    /// A type variable not used before.
    fn fresh(&mut self) -> TypePtr {
        self.binding.push(None);
        variable(self.binding.len() - 1)
    }

    /// Add the equation left = right to the list.
    fn require(&mut self, left: &TypePtr, right: &TypePtr, origin: Node) {
        self.left.push(left.clone());
        self.right.push(right.clone());
        self.origin.push(origin);
        let row = self.equations.add_labelled_row(&format!("{} = {}", show(left), show(right)));
        self.equations.set(row, 0, row + 1);
    }

    /// A node of the expression tree and the type variable that stands for its type.
    fn node(&mut self, label: &str) -> Part {
        let view = self.tree.create_labelled(0, label);
        let ty = self.fresh();
        self.tree.note(view, show(&ty));
        self.parts.push(Part { view, label: label.to_string(), ty });
        self.parts[self.parts.len() - 1].clone()
    }

    /// Follow the substitution from a variable to what it stands for, as far as it is known.
    fn resolve(&self, ty: &TypePtr) -> TypePtr {
        let mut ty = ty.clone();
        while let Type::Var(number) = *ty {
            match &self.binding[number] {
                Some(bound) => ty = bound.clone(),
                None => break,
            }
        }
        ty
    }

    /// Whether a variable appears anywhere inside a type, once the substitution is applied.
    fn occurs(&self, variable: usize, ty: &TypePtr) -> bool {
        let ty = self.resolve(ty);
        match &*ty {
            Type::Var(number) => *number == variable,
            Type::Fun(left, right) => self.occurs(variable, left) || self.occurs(variable, right),
            Type::Base(_) => false,
        }
    }

    /// Extend the substitution: from now on the variable stands for the type.
    fn bind(&mut self, variable: usize, ty: &TypePtr, equation: usize) {
        self.binding[variable] = Some(ty.clone());
        let row = self.substitution.add_labelled_row(&format!("t{variable} := {}", show(ty)));
        self.substitution.set(row, 0, equation + 1);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Cannot hold");
    t.legend("visited", "Solved");
    t.legend("done", "Typed");
    t.note(format!("Expression: {}", input["text"].as_str()));
    let mut inference = Inference::new(t);
    let mut names = Vec::new();
    let mut types = Vec::new();
    let whole = inference.generate(&input["expression"], &mut names, &mut types);
    let problem = inference.solve();
    if !problem.is_empty() {
        t.note(format!("Type error, {problem}"));
        return;
    }
    for part in &inference.parts {
        inference.tree.mark(part.view, "done");
        t.note(format!("{} = {}, the type of {}", show(&part.ty), show(&inference.apply(&part.ty)), part.label));
    }
    t.note(format!("The expression has type {}", show(&inference.apply(&whole.ty))));
}
