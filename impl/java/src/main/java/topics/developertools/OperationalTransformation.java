// Operational transformation: two clients edit copies of one text at the same time and a server
// puts their operations in one order. An operation says where it acts: insert a character at a position,
// or delete the character at a position. A position is only right for the text the operation was made on,
// so before an operation is applied to a copy that has already taken a concurrent one, it is transformed
// against it: shifted right past an insertion before it, left past a deletion before it. Both sides
// transform, and all copies end with the same text.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.List;

public final class OperationalTransformation {
    private OperationalTransformation() {}

    private static final int SERVER = 0; // the columns of the table: where an operation acts at the server,
    private static final int OTHER = 1; // and at the other client

    /**
     * An operation. `kind` is "insert", "delete", or "nothing" once there is nothing left to do; `site` is
     * the client that made it: 0 for A, 1 for B.
     */
    public record Op(String kind, int position, String letter, int site) {
        public Op at(int place) {
            return new Op(kind, place, letter, site);
        }

        public String describe() {
            if (kind.equals("insert")) {
                return "insert " + letter + " at " + position;
            }
            return "delete at " + position;
        }
    }

    /**
     * Both operations were made on the same text. Return `op` as it has to be applied to a copy on which
     * `against` has already been applied.
     */
    public static Op transform(Op op, Op against) {
        if (op.kind().equals("nothing") || against.kind().equals("nothing")) {
            return op;
        }
        boolean inserting = op.kind().equals("insert");
        if (against.kind().equals("insert")) {
            if (op.position() < against.position()) {
                return op;
            }
            if (inserting && op.position() == against.position() && op.site() < against.site()) {
                return op; // two insertions at one place: the lower client goes first, on every copy
            }
            return op.at(op.position() + 1);
        }
        if (op.position() < against.position() || (inserting && op.position() == against.position())) {
            return op;
        }
        if (op.position() > against.position()) {
            return op.at(op.position() - 1);
        }
        return new Op("nothing", op.position(), "", op.site()); // both deleted the same character
    }

    /**
     * Carry out an operation on a copy of the text. A position past the end, which only an untransformed
     * operation can have, is treated as the end.
     */
    public static void apply(TracedText copy, Op op, String state) {
        if (op.kind().equals("insert")) {
            int position = Math.min(op.position(), copy.size());
            copy.insert(position, op.letter());
            copy.mark(position, state);
        } else if (op.kind().equals("delete") && op.position() < copy.size()) {
            copy.remove(op.position());
        }
    }

    /** Write into the table where an operation acted on another copy. */
    private static void show(TracedGrid table, int row, int column, Op made, Op applied) {
        if (applied.kind().equals("nothing")) {
            table.setText(row, column, "none");
            table.mark(row, column, "frontier");
            return;
        }
        table.set(row, column, applied.position());
        if (applied.position() != made.position()) {
            table.mark(row, column, "frontier");
        }
    }

    /**
     * One round: A and B each make an operation on the same text without knowing of the other's. The server
     * takes A's first.
     */
    private static void editTogether(Op a, Op b, TracedText clientA, TracedText server, TracedText clientB,
            TracedGrid table, boolean transforming, Tracer t) {
        t.set("phase", "both clients edit");
        int rowA = table.addRow("A: " + a.describe());
        apply(clientA, a, "done");
        int rowB = table.addRow("B: " + b.describe());
        apply(clientB, b, "done");

        t.set("phase", "the server orders them");
        apply(server, a, "path");
        show(table, rowA, SERVER, a, a);
        Op bAfterA = transforming ? transform(b, a) : b; // B did not know of a when it made b
        apply(server, bAfterA, "path");
        show(table, rowB, SERVER, b, bAfterA);

        t.set("phase", "the clients catch up");
        apply(clientA, bAfterA, "path"); // A is where the server was when it applied b
        show(table, rowB, OTHER, b, bAfterA);
        Op aAfterB = transforming ? transform(a, b) : a; // B has applied its own b already
        apply(clientB, aAfterB, "path");
        show(table, rowA, OTHER, a, aAfterB);
    }

    private static Op read(Json step, int site) {
        String kind = step.get("do").asString();
        return new Op(kind, step.get("at").asInt(), kind.equals("insert") ? step.get("char").asString() : "", site);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Typed on this copy");
        t.legend("path", "Arrived from elsewhere");
        t.legend("frontier", "Changed by transformation");
        String text = input.get("text").asString();
        TracedText clientA = t.text("client A", text);
        TracedText server = t.text("server", text);
        TracedText clientB = t.text("client B", text);
        TracedGrid table = t.table("where each operation acts", List.of(), List.of("at the server", "at the other client"));
        boolean transforming = input.get("transform").asBoolean();
        for (Json step : input.get("rounds").asList()) {
            editTogether(read(step.get("A"), 0), read(step.get("B"), 1), clientA, server, clientB, table, transforming, t);
            if (!clientA.toString().equals(clientB.toString())) {
                break;
            }
        }
        String a = clientA.toString();
        String b = clientB.toString();
        if (!a.equals(b) || !a.equals(server.toString())) {
            t.note("The copies have diverged: A reads " + a + ", the server reads " + server + " and B reads " + b
                    + ". A position made on one text was used on another");
        } else if (transforming) {
            t.note("All three copies read " + a + ". On each copy, an operation that arrived from elsewhere was"
                    + " first adjusted for what that copy had already taken");
        } else {
            t.note("All three copies read " + a + ", with nothing transformed: this time the operations happened to"
                    + " give the same text in either order");
        }
    }
}
