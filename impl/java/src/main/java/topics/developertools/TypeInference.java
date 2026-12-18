// Type inference by unification: give every part of an expression a type variable, write down the
// equations the expression's shape demands between them, and solve the equations one at a time by
// building up a substitution.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TypeInference {
    private TypeInference() {}

    /** A type: a variable t0, t1, ..., a base type (int or bool), or a function type left -> right. */
    public sealed interface Type permits Variable, Base, Function {}

    public record Variable(int number) implements Type {}

    public record Base(String name) implements Type {}

    public record Function(Type left, Type right) implements Type {}

    private static final Type INT = new Base("int");
    private static final Type BOOL = new Base("bool");

    /** A type as text; a function type on the left of an arrow gets brackets. */
    public static String show(Type ty) {
        if (ty instanceof Variable variable) {
            return "t" + variable.number();
        }
        if (ty instanceof Base named) {
            return named.name();
        }
        Function function = (Function) ty;
        String left = show(function.left());
        if (function.left() instanceof Function) {
            left = "(" + left + ")";
        }
        return left + " -> " + show(function.right());
    }

    /** A part of the expression: its node in the picture, what the node says and its type. */
    public record Part(TracedNode view, String label, Type type) {}

    /** The equations collected from an expression and the substitution that solves them so far. */
    public static final class Inference {
        private final Tracer t;
        private final List<Type> left = new ArrayList<>(); // equation k says left[k] = right[k]
        private final List<Type> right = new ArrayList<>();
        private final List<TracedNode> origin = new ArrayList<>(); // the part each equation came from
        private final List<Type> binding = new ArrayList<>(); // what variable v stands for, once known
        final List<Part> parts = new ArrayList<>(); // every part of the expression, in the order met
        private final TracedNodes tree;
        private final TracedGrid equations;
        private final TracedGrid substitution;

        public Inference(Tracer t) {
            this.t = t;
            tree = t.nodes("expression", "tree");
            equations = t.table("equations", List.of(), List.of("number"));
            substitution = t.table("substitution", List.of(), List.of("from equation"));
        }

        /** A type variable not used before. */
        private Type fresh() {
            binding.add(null);
            return new Variable(binding.size() - 1);
        }

        /** Add the equation left = right to the list. */
        private void require(Type left, Type right, TracedNode origin) {
            this.left.add(left);
            this.right.add(right);
            this.origin.add(origin);
            int row = equations.addRow(show(left) + " = " + show(right));
            equations.set(row, 0, row + 1);
        }

        /** A node of the expression tree and the type variable that stands for its type. */
        private Part node(String label) {
            TracedNode view = tree.create(0, label);
            Type ty = fresh();
            view.note(show(ty));
            Part part = new Part(view, label, ty);
            parts.add(part);
            return part;
        }

        /**
         * Walk the expression, giving each part a type variable and writing down what its shape demands.
         * `names` and `types` are the variables in scope, innermost last. Returns the part's node and type.
         */
        public Part generate(Json expression, List<String> names, List<Type> types) {
            String kind = expression.get(0).asString();
            switch (kind) {
                case "int" -> {
                    Part part = node(String.valueOf(expression.get(1).asInt()));
                    require(part.type(), INT, part.view());
                    return part;
                }
                case "true", "false" -> {
                    Part part = node(kind);
                    require(part.type(), BOOL, part.view());
                    return part;
                }
                case "var" -> {
                    String name = expression.get(1).asString();
                    Part part = node(name);
                    int position = names.size() - 1;
                    while (position >= 0 && !names.get(position).equals(name)) {
                        position--;
                    }
                    if (position < 0) {
                        throw new IllegalArgumentException(name + " is not defined");
                    }
                    require(part.type(), types.get(position), part.view());
                    return part;
                }
                case "fun" -> { // fun x. body
                    String name = expression.get(1).asString();
                    Part part = node("fun " + name);
                    Type parameter = fresh();
                    names.add(name);
                    types.add(parameter);
                    Part body = generate(expression.get(2), names, types);
                    names.remove(names.size() - 1);
                    types.remove(types.size() - 1);
                    part.view().setChild("0", body.view());
                    require(part.type(), new Function(parameter, body.type()), part.view());
                    return part;
                }
                case "app" -> { // f x
                    Part part = node("apply");
                    Part callee = generate(expression.get(1), names, types);
                    part.view().setChild("0", callee.view());
                    Part argument = generate(expression.get(2), names, types);
                    part.view().setChild("1", argument.view());
                    require(callee.type(), new Function(argument.type(), part.type()), part.view());
                    return part;
                }
                case "add" -> { // a + b
                    Part part = node("+");
                    Part first = generate(expression.get(1), names, types);
                    part.view().setChild("0", first.view());
                    Part second = generate(expression.get(2), names, types);
                    part.view().setChild("1", second.view());
                    require(first.type(), INT, part.view());
                    require(second.type(), INT, part.view());
                    require(part.type(), INT, part.view());
                    return part;
                }
                case "if" -> { // if c then a else b
                    Part part = node("if");
                    Part condition = generate(expression.get(1), names, types);
                    part.view().setChild("0", condition.view());
                    Part then = generate(expression.get(2), names, types);
                    part.view().setChild("1", then.view());
                    Part otherwise = generate(expression.get(3), names, types);
                    part.view().setChild("2", otherwise.view());
                    require(condition.type(), BOOL, part.view());
                    require(then.type(), otherwise.type(), part.view());
                    require(part.type(), then.type(), part.view());
                    return part;
                }
                default -> throw new IllegalArgumentException("unknown kind of expression: " + kind);
            }
        }

        /** Follow the substitution from a variable to what it stands for, as far as it is known. */
        private Type resolve(Type ty) {
            while (ty instanceof Variable variable && binding.get(variable.number()) != null) {
                ty = binding.get(variable.number());
            }
            return ty;
        }

        /** Whether a variable appears anywhere inside a type, once the substitution is applied. */
        private boolean occurs(int variable, Type ty) {
            Type resolved = resolve(ty);
            if (resolved instanceof Variable other) {
                return other.number() == variable;
            }
            if (resolved instanceof Function function) {
                return occurs(variable, function.left()) || occurs(variable, function.right());
            }
            return false;
        }

        /** A type with every solved variable replaced by what it stands for, all the way down. */
        public Type apply(Type ty) {
            Type resolved = resolve(ty);
            if (resolved instanceof Function function) {
                return new Function(apply(function.left()), apply(function.right()));
            }
            return resolved;
        }

        /** Extend the substitution: from now on the variable stands for the type. */
        private void bind(int variable, Type ty, int equation) {
            binding.set(variable, ty);
            int row = substitution.addRow("t" + variable + " := " + show(ty));
            substitution.set(row, 0, equation + 1);
        }

        /**
         * Unify the two sides of each equation in turn; equations between function types add two more.
         * Returns "" when every equation holds, or a description of the first one that cannot.
         */
        public String solve() {
            int k = 0;
            while (k < left.size()) {
                equations.mark(k, 0, "active");
                Type a = resolve(left.get(k));
                Type b = resolve(right.get(k));
                t.set("unify", show(a) + " with " + show(b));
                String problem = "";
                if (a instanceof Variable x && b instanceof Variable y && x.number() == y.number()) {
                    // the two sides are already the same variable
                } else if (a instanceof Variable x) {
                    if (occurs(x.number(), b)) {
                        problem = show(a) + " = " + show(apply(b)) + " would make " + show(a) + " contain itself";
                    } else {
                        bind(x.number(), b, k);
                    }
                } else if (b instanceof Variable y) {
                    if (occurs(y.number(), a)) {
                        problem = show(b) + " = " + show(apply(a)) + " would make " + show(b) + " contain itself";
                    } else {
                        bind(y.number(), a, k);
                    }
                } else if (a instanceof Function f && b instanceof Function g) {
                    require(f.left(), g.left(), origin.get(k));
                    require(f.right(), g.right(), origin.get(k));
                } else if (!a.equals(b)) {
                    problem = show(a) + " cannot equal " + show(b);
                }
                if (!problem.isEmpty()) {
                    equations.mark(k, 0, "rejected");
                    origin.get(k).mark("rejected");
                    return "equation " + (k + 1) + " cannot hold: " + problem;
                }
                equations.mark(k, 0, "visited");
                k++;
            }
            t.set("unify", null);
            return "";
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Cannot hold");
        t.legend("visited", "Solved");
        t.legend("done", "Typed");
        t.note("Expression: " + input.get("text").asString());
        Inference inference = new Inference(t);
        Part whole = inference.generate(input.get("expression"), new ArrayList<>(), new ArrayList<>());
        String problem = inference.solve();
        if (!problem.isEmpty()) {
            t.note("Type error, " + problem);
            return;
        }
        for (Part part : inference.parts) {
            part.view().mark("done");
            t.note(show(part.type()) + " = " + show(inference.apply(part.type())) + ", the type of " + part.label());
        }
        t.note("The expression has type " + show(inference.apply(whole.type())));
    }
}
