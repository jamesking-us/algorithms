// Move-to-front coding: replace each character by its place in a list of symbols, then move it to the front.
package topics.strings;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;

public final class MoveToFront {
    private MoveToFront() {}

    /** A linked list of the symbols in the given order. Returns its head. */
    public static TracedNode symbolList(String alphabet, TracedNodes symbols) {
        TracedNode head = symbols.create(alphabet.charAt(0), String.valueOf(alphabet.charAt(0)));
        TracedNode last = head;
        for (int k = 1; k < alphabet.length(); k++) {
            TracedNode node = symbols.create(alphabet.charAt(k), String.valueOf(alphabet.charAt(k)));
            last.setNext(node);
            last = node;
        }
        symbols.pointer("head", head);
        return head;
    }

    /** Unlink {@code node}, which follows {@code before}, and link it in at the front. Returns the new head. */
    private static TracedNode toFront(TracedNodes symbols, TracedNode head, TracedNode before, TracedNode node) {
        if (before == null) return head; // it is the head already
        before.setNext(node.next());
        node.setNext(head);
        symbols.pointer("head", node);
        return node;
    }

    /**
     * Write the place of each character in the list, which changes as it goes. Returns the list's final head.
     *
     * <p>The places are written as digits, so the list may hold at most ten symbols.
     */
    public static TracedNode encode(TracedText source, TracedNodes symbols, TracedNode head, TracedText output) {
        for (int i = 0; i < source.size(); i++) {
            char ch = source.get(i);
            TracedNode before = null;
            TracedNode node = head;
            int index = 0;
            symbols.pointer("cur", node);
            while (node.value() != ch) { // walk down the list until the character is found
                before = node;
                node = node.next();
                index++;
                symbols.pointer("cur", node);
            }
            output.append(String.valueOf(index));
            head = toFront(symbols, head, before, node);
            source.mark(i, "done");
        }
        symbols.drop("cur");
        return head;
    }

    /** Undo the coding with a list that starts the same way and makes exactly the same moves. */
    public static String decode(TracedText output, TracedNodes symbols, TracedNode head, TracedText decoded) {
        for (int k = 0; k < output.size(); k++) {
            int index = output.get(k) - '0';
            TracedNode before = null;
            TracedNode node = head;
            symbols.pointer("cur", node);
            for (int step = 0; step < index; step++) {
                before = node;
                node = node.next();
                symbols.pointer("cur", node);
            }
            decoded.append(String.valueOf((char) node.value()));
            head = toFront(symbols, head, before, node);
        }
        symbols.drop("cur");
        return decoded.toString();
    }

    /** Free every node of the list. */
    public static void release(TracedNodes symbols, TracedNode head) {
        symbols.drop("head");
        TracedNode node = head;
        while (node != null) {
            TracedNode after = node.next();
            symbols.free(node);
            node = after;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Encoded");
        TracedText source = t.text("input", input.get("text").asString());
        TracedText output = t.text("output", "");
        output.align(source, 0);
        // A real coder starts with all 256 byte values.
        StringBuilder alphabet = new StringBuilder();
        source.toString().chars().distinct().sorted().forEach(ch -> alphabet.append((char) ch));
        TracedNodes symbols = t.nodes("symbols", "list");
        TracedNode head = encode(source, symbols, symbolList(alphabet.toString(), symbols), output);
        long zeros = output.toString().chars().filter(ch -> ch == '0').count();
        t.note("Zeros, each the same character as the one before: " + zeros + " of " + output.size());
        release(symbols, head);
        t.note("The decoder starts from the same list as the encoder did");
        TracedText decoded = t.text("decoded", "");
        decode(output, symbols, symbolList(alphabet.toString(), symbols), decoded);
        t.note("Making the same moves, the decoder got back " + decoded);
    }
}
