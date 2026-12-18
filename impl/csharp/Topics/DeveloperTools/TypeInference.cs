// Type inference by unification: give every part of an expression a type variable, write down the
// equations the expression's shape demands between them, and solve the equations one at a time by
// building up a substitution.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class TypeInference
{
    /// <summary>A type: a variable t0, t1, ..., a base type (int or bool), or a function type left -> right.</summary>
    public abstract record Type;

    public sealed record Variable(int Number) : Type;

    public sealed record Base(string Name) : Type;

    public sealed record Function(Type Left, Type Right) : Type;

    private static readonly Type Int = new Base("int");
    private static readonly Type Bool = new Base("bool");

    /// <summary>A type as text; a function type on the left of an arrow gets brackets.</summary>
    public static string Show(Type ty)
    {
        switch (ty)
        {
            case Variable variable:
                return $"t{variable.Number}";
            case Base named:
                return named.Name;
            default:
                var function = (Function)ty;
                string left = Show(function.Left);
                if (function.Left is Function)
                {
                    left = $"({left})";
                }
                return $"{left} -> {Show(function.Right)}";
        }
    }

    /// <summary>The equations collected from an expression and the substitution that solves them so far.</summary>
    public sealed class Inference
    {
        private readonly Tracer _t;
        private readonly List<Type> _left = []; // equation k says _left[k] = _right[k]
        private readonly List<Type> _right = [];
        private readonly List<TracedNode> _origin = []; // the part of the expression each equation came from
        private readonly List<Type?> _binding = []; // _binding[v] is what variable v stands for, once known
        private readonly TracedNodes _tree;
        private readonly TracedGrid _equations;
        private readonly TracedGrid _substitution;

        /// <summary>Every part of the expression, in the order they were met.</summary>
        public List<TracedNode> Nodes { get; } = [];
        public List<string> NodeLabel { get; } = [];
        public List<Type> NodeType { get; } = [];

        public Inference(Tracer t)
        {
            _t = t;
            _tree = t.Nodes("expression", "tree");
            _equations = t.Table("equations", [], ["number"]);
            _substitution = t.Table("substitution", [], ["from equation"]);
        }

        /// <summary>A type variable not used before.</summary>
        private Type Fresh()
        {
            _binding.Add(null);
            return new Variable(_binding.Count - 1);
        }

        /// <summary>Add the equation left = right to the list.</summary>
        private void Require(Type left, Type right, TracedNode origin)
        {
            _left.Add(left);
            _right.Add(right);
            _origin.Add(origin);
            int row = _equations.AddRow($"{Show(left)} = {Show(right)}");
            _equations.Set(row, 0, row + 1);
        }

        /// <summary>A node of the expression tree and the type variable that stands for its type.</summary>
        private (TracedNode View, Type Type) Node(string label)
        {
            TracedNode view = _tree.Create(0, label);
            Type ty = Fresh();
            view.Note(Show(ty));
            Nodes.Add(view);
            NodeLabel.Add(label);
            NodeType.Add(ty);
            return (view, ty);
        }

        /// <summary>
        /// Walk the expression, giving each part a type variable and writing down what its shape demands.
        /// `names` and `types` are the variables in scope, innermost last. Returns the part's node and type.
        /// </summary>
        public (TracedNode View, Type Type) Generate(JsonElement expression, List<string> names, List<Type> types)
        {
            string kind = expression[0].GetString()!;
            TracedNode view;
            Type ty;
            switch (kind)
            {
                case "int":
                    (view, ty) = Node(expression[1].GetInt32().ToString());
                    Require(ty, Int, view);
                    break;
                case "true":
                case "false":
                    (view, ty) = Node(kind);
                    Require(ty, Bool, view);
                    break;
                case "var":
                {
                    string name = expression[1].GetString()!;
                    (view, ty) = Node(name);
                    int position = names.Count - 1;
                    while (position >= 0 && names[position] != name)
                    {
                        position--;
                    }
                    if (position < 0)
                    {
                        throw new ArgumentException($"{name} is not defined");
                    }
                    Require(ty, types[position], view);
                    break;
                }
                case "fun": // fun x. body
                {
                    string name = expression[1].GetString()!;
                    (view, ty) = Node($"fun {name}");
                    Type parameter = Fresh();
                    names.Add(name);
                    types.Add(parameter);
                    (TracedNode bodyView, Type body) = Generate(expression[2], names, types);
                    names.RemoveAt(names.Count - 1);
                    types.RemoveAt(types.Count - 1);
                    view.SetChild("0", bodyView);
                    Require(ty, new Function(parameter, body), view);
                    break;
                }
                case "app": // f x
                {
                    (view, ty) = Node("apply");
                    (TracedNode calleeView, Type callee) = Generate(expression[1], names, types);
                    view.SetChild("0", calleeView);
                    (TracedNode argumentView, Type argument) = Generate(expression[2], names, types);
                    view.SetChild("1", argumentView);
                    Require(callee, new Function(argument, ty), view);
                    break;
                }
                case "add": // a + b
                {
                    (view, ty) = Node("+");
                    (TracedNode firstView, Type first) = Generate(expression[1], names, types);
                    view.SetChild("0", firstView);
                    (TracedNode secondView, Type second) = Generate(expression[2], names, types);
                    view.SetChild("1", secondView);
                    Require(first, Int, view);
                    Require(second, Int, view);
                    Require(ty, Int, view);
                    break;
                }
                case "if": // if c then a else b
                {
                    (view, ty) = Node("if");
                    (TracedNode conditionView, Type condition) = Generate(expression[1], names, types);
                    view.SetChild("0", conditionView);
                    (TracedNode thenView, Type then) = Generate(expression[2], names, types);
                    view.SetChild("1", thenView);
                    (TracedNode elseView, Type otherwise) = Generate(expression[3], names, types);
                    view.SetChild("2", elseView);
                    Require(condition, Bool, view);
                    Require(then, otherwise, view);
                    Require(ty, then, view);
                    break;
                }
                default:
                    throw new ArgumentException($"unknown kind of expression: {kind}");
            }
            return (view, ty);
        }

        /// <summary>Follow the substitution from a variable to what it stands for, as far as it is known.</summary>
        private Type Resolve(Type ty)
        {
            while (ty is Variable variable && _binding[variable.Number] is Type bound)
            {
                ty = bound;
            }
            return ty;
        }

        /// <summary>Whether a variable appears anywhere inside a type, once the substitution is applied.</summary>
        private bool Occurs(int variable, Type ty) => Resolve(ty) switch
        {
            Variable other => other.Number == variable,
            Function function => Occurs(variable, function.Left) || Occurs(variable, function.Right),
            _ => false,
        };

        /// <summary>A type with every solved variable replaced by what it stands for, all the way down.</summary>
        public Type Apply(Type ty)
        {
            ty = Resolve(ty);
            if (ty is Function function)
            {
                return new Function(Apply(function.Left), Apply(function.Right));
            }
            return ty;
        }

        /// <summary>Extend the substitution: from now on the variable stands for the type.</summary>
        private void Bind(int variable, Type ty, int equation)
        {
            _binding[variable] = ty;
            int row = _substitution.AddRow($"t{variable} := {Show(ty)}");
            _substitution.Set(row, 0, equation + 1);
        }

        /// <summary>
        /// Unify the two sides of each equation in turn; equations between function types add two more.
        /// Returns "" when every equation holds, or a description of the first one that cannot.
        /// </summary>
        public string Solve()
        {
            int k = 0;
            while (k < _left.Count)
            {
                _equations.Mark(k, 0, "active");
                Type left = Resolve(_left[k]);
                Type right = Resolve(_right[k]);
                _t.Set("unify", $"{Show(left)} with {Show(right)}");
                string problem = "";
                if (left is Variable a && right is Variable b && a.Number == b.Number)
                {
                    // the two sides are already the same variable
                }
                else if (left is Variable leftVariable)
                {
                    if (Occurs(leftVariable.Number, right))
                    {
                        problem = $"{Show(left)} = {Show(Apply(right))} would make {Show(left)} contain itself";
                    }
                    else
                    {
                        Bind(leftVariable.Number, right, k);
                    }
                }
                else if (right is Variable rightVariable)
                {
                    if (Occurs(rightVariable.Number, left))
                    {
                        problem = $"{Show(right)} = {Show(Apply(left))} would make {Show(right)} contain itself";
                    }
                    else
                    {
                        Bind(rightVariable.Number, left, k);
                    }
                }
                else if (left is Function leftFunction && right is Function rightFunction)
                {
                    Require(leftFunction.Left, rightFunction.Left, _origin[k]);
                    Require(leftFunction.Right, rightFunction.Right, _origin[k]);
                }
                else if (left != right)
                {
                    problem = $"{Show(left)} cannot equal {Show(right)}";
                }
                if (problem != "")
                {
                    _equations.Mark(k, 0, "rejected");
                    _origin[k].Mark("rejected");
                    return $"equation {k + 1} cannot hold: {problem}";
                }
                _equations.Mark(k, 0, "visited");
                k++;
            }
            _t.Set("unify", null);
            return "";
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Cannot hold");
        t.Legend("visited", "Solved");
        t.Legend("done", "Typed");
        t.Note($"Expression: {input.GetProperty("text").GetString()}");
        var inference = new Inference(t);
        (_, Type whole) = inference.Generate(input.GetProperty("expression"), [], []);
        string problem = inference.Solve();
        if (problem != "")
        {
            t.Note($"Type error, {problem}");
            return;
        }
        for (int k = 0; k < inference.Nodes.Count; k++)
        {
            inference.Nodes[k].Mark("done");
            string variable = Show(inference.NodeType[k]);
            t.Note($"{variable} = {Show(inference.Apply(inference.NodeType[k]))}, the type of {inference.NodeLabel[k]}");
        }
        t.Note($"The expression has type {Show(inference.Apply(whole))}");
    }
}
