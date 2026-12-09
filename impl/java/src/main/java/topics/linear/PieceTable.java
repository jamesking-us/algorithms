// Piece table: a document kept as a list of pieces, each a span of one of two buffers. The original
// text is never changed and typed text is only ever appended to the add buffer, so an edit changes
// the list of pieces and never moves the text.
package topics.linear;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * The document is the pieces read in order. A piece says which buffer, where in it, and how long.
 *
 * <p>Each piece is a node in a linked list; its value is its length, and it shows the text it stands for.
 */
public final class PieceTable {
    private static final int ORIGINAL = 0;
    private static final int ADD = 1;

    private final TracedText[] buffers;
    private final TracedNodes list;
    private final List<Integer> bufferOf = new ArrayList<>(); // bufferOf[node id]: which buffer the piece is a span of
    private final List<Integer> startOf = new ArrayList<>(); // startOf[node id]: where in that buffer it starts
    private TracedNode head;
    private int shown = -1; // the buffer in which a piece's span is highlighted, or -1

    /** Two pieces either side of a boundary; either may be null. */
    private record Boundary(TracedNode before, TracedNode after) {}

    public PieceTable(Tracer t, String text) {
        TracedText original = t.text("original", text);
        TracedText added = t.text("add buffer", "");
        buffers = new TracedText[] {original, added};
        list = t.nodes("pieces", "list");
        if (!text.isEmpty()) {
            head = piece(ORIGINAL, 0, text.length());
        }
        list.pointer("head", head);
    }

    /** A new piece: {@code length} characters of a buffer from {@code start}. */
    private TracedNode piece(int buffer, int start, int length) {
        TracedNode node = list.create(length); // drawn as its length: a span of text does not fit a node
        bufferOf.add(buffer);
        startOf.add(start);
        node.note((buffer == ORIGINAL ? "orig " : "add ") + start);
        return node;
    }

    /** Highlight in its buffer the span a piece stands for, or no span if {@code node} is null. */
    private void showSpan(TracedNode node) {
        int buffer = node == null ? -1 : bufferOf.get(node.id());
        if (shown != -1 && shown != buffer) {
            buffers[shown].range("piece", 0, -1);
        }
        if (node != null) {
            int start = startOf.get(node.id());
            buffers[buffer].range("piece", start, start + node.peek() - 1);
        }
        shown = buffer;
    }

    /**
     * Make a piece boundary at {@code position} and return the pieces either side of it.
     *
     * <p>Walk the list, skipping whole pieces. If the position falls inside a piece, replace that
     * piece by two: the characters before the position and those from it on.
     */
    private Boundary splitAt(int position) {
        TracedNode before = null;
        TracedNode node = head;
        while (node != null) {
            list.pointer("cur", node);
            showSpan(node);
            int length = node.value();
            if (position < length) {
                break;
            }
            position -= length; // the whole piece comes before the position
            before = node;
            node = node.next();
        }
        list.drop("cur");
        showSpan(null);
        if (node == null || position == 0) {
            return new Boundary(before, node);
        }
        // The position is inside this piece: split it in two.
        int buffer = bufferOf.get(node.id());
        int start = startOf.get(node.id());
        TracedNode left = piece(buffer, start, position);
        TracedNode right = piece(buffer, start + position, node.peek() - position);
        left.setNext(right);
        right.setNext(node.next());
        link(before, left);
        list.free(node);
        return new Boundary(left, right);
    }

    /** Make {@code node} follow {@code before}, or be the first piece if {@code before} is null. */
    private void link(TracedNode before, TracedNode node) {
        if (before == null) {
            head = node;
            list.pointer("head", node);
        } else {
            before.setNext(node);
        }
    }

    /** Insert text before character {@code position}: append it to the add buffer and link in one new piece. */
    public void insert(int position, String text) {
        Boundary boundary = splitAt(position);
        int start = buffers[ADD].size();
        buffers[ADD].append(text);
        TracedNode node = piece(ADD, start, text.length());
        node.setNext(boundary.after());
        link(boundary.before(), node);
    }

    /** Delete {@code count} characters from {@code position}: cut at both ends and unlink the pieces between. */
    public void delete(int position, int count) {
        TracedNode last = splitAt(position + count).after();
        Boundary boundary = splitAt(position);
        link(boundary.before(), last);
        TracedNode node = boundary.after();
        while (node != last) {
            TracedNode following = node.next();
            list.free(node);
            node = following;
        }
    }

    /** The document, untraced: the pieces' text in order. */
    @Override
    public String toString() {
        StringBuilder text = new StringBuilder();
        for (TracedNode node = head; node != null; node = node.next()) {
            int start = startOf.get(node.id());
            text.append(buffers[bufferOf.get(node.id())].toString(), start, start + node.peek());
        }
        return text.toString();
    }

    public static void run(Json input, Tracer t) {
        PieceTable table = new PieceTable(t, input.get("text").asString());
        t.set("document", table.toString());
        for (Json operation : input.get("operations").asList()) {
            int position = operation.get(1).asInt();
            if (operation.get(0).asString().equals("insert")) {
                String text = operation.get(2).asString();
                t.note("Insert \"" + text + "\" before character " + position);
                table.insert(position, text);
            } else {
                int count = operation.get(2).asInt();
                t.note("Delete " + count + " characters from character " + position);
                table.delete(position, count);
            }
            t.set("document", table.toString());
        }
    }
}
