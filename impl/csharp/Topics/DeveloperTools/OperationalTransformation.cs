// Operational transformation: two clients edit copies of one text at the same time and a server
// puts their operations in one order. An operation says where it acts: insert a character at a position,
// or delete the character at a position. A position is only right for the text the operation was made on,
// so before an operation is applied to a copy that has already taken a concurrent one, it is transformed
// against it: shifted right past an insertion before it, left past a deletion before it. Both sides
// transform, and all copies end with the same text.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class OperationalTransformation
{
    private const int Server = 0; // the columns of the table: where an operation acts at the server,
    private const int Other = 1; // and at the other client

    /// <summary>An operation. Kind is "insert", "delete", or "nothing" once there is nothing left to do;
    /// Site is the client that made it: 0 for A, 1 for B.</summary>
    public sealed record Op(string Kind, int Position, string Char, int Site)
    {
        public Op At(int position) => this with { Position = position };

        public string Describe() => Kind == "insert" ? $"insert {Char} at {Position}" : $"delete at {Position}";
    }

    /// <summary>Both operations were made on the same text. Return `op` as it has to be applied to a copy
    /// on which `against` has already been applied.</summary>
    public static Op Transform(Op op, Op against)
    {
        if (op.Kind == "nothing" || against.Kind == "nothing")
        {
            return op;
        }
        if (against.Kind == "insert")
        {
            if (op.Position < against.Position)
            {
                return op;
            }
            if (op.Kind == "insert" && op.Position == against.Position && op.Site < against.Site)
            {
                return op; // two insertions at one place: the lower client goes first, on every copy
            }
            return op.At(op.Position + 1);
        }
        if (op.Position < against.Position || (op.Kind == "insert" && op.Position == against.Position))
        {
            return op;
        }
        if (op.Position > against.Position)
        {
            return op.At(op.Position - 1);
        }
        return new Op("nothing", op.Position, "", op.Site); // both deleted the same character
    }

    /// <summary>Carry out an operation on a copy of the text. A position past the end, which only an
    /// untransformed operation can have, is treated as the end.</summary>
    public static void Apply(TracedText copy, Op op, string state)
    {
        if (op.Kind == "insert")
        {
            int position = Math.Min(op.Position, copy.Length);
            copy.Insert(position, op.Char);
            copy.Mark(position, state);
        }
        else if (op.Kind == "delete" && op.Position < copy.Length)
        {
            copy.Remove(op.Position);
        }
    }

    /// <summary>Write into the table where an operation acted on another copy.</summary>
    private static void Show(TracedGrid table, int row, int column, Op made, Op applied)
    {
        if (applied.Kind == "nothing")
        {
            table.SetText(row, column, "none");
            table.Mark(row, column, "frontier");
            return;
        }
        table.Set(row, column, applied.Position);
        if (applied.Position != made.Position)
        {
            table.Mark(row, column, "frontier");
        }
    }

    /// <summary>One round: A and B each make an operation on the same text without knowing of the
    /// other's. The server takes A's first.</summary>
    private static void EditTogether(Op a, Op b, TracedText clientA, TracedText server, TracedText clientB,
        TracedGrid table, bool transforming, Tracer t)
    {
        t.Set("phase", "both clients edit");
        int rowA = table.AddRow("A: " + a.Describe());
        Apply(clientA, a, "done");
        int rowB = table.AddRow("B: " + b.Describe());
        Apply(clientB, b, "done");

        t.Set("phase", "the server orders them");
        Apply(server, a, "path");
        Show(table, rowA, Server, a, a);
        Op bAfterA = transforming ? Transform(b, a) : b; // B did not know of a when it made b
        Apply(server, bAfterA, "path");
        Show(table, rowB, Server, b, bAfterA);

        t.Set("phase", "the clients catch up");
        Apply(clientA, bAfterA, "path"); // A is where the server was when it applied b
        Show(table, rowB, Other, b, bAfterA);
        Op aAfterB = transforming ? Transform(a, b) : a; // B has applied its own b already
        Apply(clientB, aAfterB, "path");
        Show(table, rowA, Other, a, aAfterB);
    }

    private static Op Read(JsonElement step, int site)
    {
        string kind = step.GetProperty("do").GetString()!;
        return new Op(kind, step.GetProperty("at").GetInt32(), kind == "insert" ? step.GetProperty("char").GetString()! : "",
            site);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Typed on this copy");
        t.Legend("path", "Arrived from elsewhere");
        t.Legend("frontier", "Changed by transformation");
        string text = input.GetProperty("text").GetString()!;
        TracedText clientA = t.Text("client A", text);
        TracedText server = t.Text("server", text);
        TracedText clientB = t.Text("client B", text);
        TracedGrid table = t.Table("where each operation acts", [], ["at the server", "at the other client"]);
        bool transforming = input.GetProperty("transform").GetBoolean();
        foreach (JsonElement step in input.GetProperty("rounds").EnumerateArray())
        {
            EditTogether(Read(step.GetProperty("A"), 0), Read(step.GetProperty("B"), 1), clientA, server, clientB, table,
                transforming, t);
            if (clientA.ToString() != clientB.ToString())
            {
                break;
            }
        }
        string a = clientA.ToString();
        string b = clientB.ToString();
        if (a != b || a != server.ToString())
        {
            t.Note($"The copies have diverged: A reads {a}, the server reads {server} and B reads {b}. "
                + "A position made on one text was used on another");
        }
        else if (transforming)
        {
            t.Note($"All three copies read {a}. On each copy, an operation that arrived from elsewhere was first "
                + "adjusted for what that copy had already taken");
        }
        else
        {
            t.Note($"All three copies read {a}, with nothing transformed: this time the operations happened to give "
                + "the same text in either order");
        }
    }
}
