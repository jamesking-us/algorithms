// Regular expressions by backtracking: try one way to match, and when it fails, go back and try the next.
package topics.strings;

import algoviz.Json;
import algoviz.TracedText;
import algoviz.Tracer;

/**
 * Matches a whole text against an expression of characters, {@code .} and the repetitions {@code *}, {@code +} and {@code ?}.
 *
 * <p>A repetition applies to the single character or {@code .} before it. Repetitions are greedy:
 * they try to take as many characters as they can, and give them back one at a time.
 */
public final class BacktrackingRegex {
    private final TracedText regex;
    private final TracedText text;
    private final Tracer t;
    private int calls = 0;

    public BacktrackingRegex(TracedText regex, TracedText text, Tracer t) {
        this.regex = regex;
        this.text = text;
        this.t = t;
    }

    /** Does the character or {@code .} at regex[r] match text[i]? */
    private boolean one(int r, int i) {
        if (i >= text.size()) return false;
        if (regex.peek(r) == '.') return true;
        return regex.equal(r, text, i);
    }

    /** Does regex[r:] match all of text[i:]? Tries each choice in turn, most greedy first. */
    private boolean matchHere(int r, int i) {
        calls++;
        t.enter("match", "r", r, "i", i);
        t.set("calls", calls);
        regex.pointer("r", r);
        text.pointer("i", i);
        boolean found = attempt(r, i);
        t.exit();
        return found;
    }

    private boolean attempt(int r, int i) {
        if (r == regex.size()) {
            return i == text.size(); // the expression is used up: the text must be too
        }
        char op = r + 1 < regex.size() ? regex.peek(r + 1) : '\0';
        if (op != '?' && op != '*' && op != '+') { // a single character or `.`
            return one(r, i) && matchHere(r + 1, i + 1);
        }
        // A repetition: the range named after it shows the characters it has taken.
        String piece = "" + regex.peek(r) + op + " at " + r;
        if (op == '?') { // take one, or else take none
            if (one(r, i)) {
                text.range(piece, i, i);
                if (matchHere(r + 2, i + 1)) return true;
                text.range(piece, i, i - 1);
            }
            return matchHere(r + 2, i);
        }
        // * and +: take as many as possible, then give them back one at a time.
        int fewest = op == '+' ? 1 : 0;
        int most = 0;
        while (one(r, i + most)) most++;
        for (int taken = most; taken >= fewest; taken--) {
            text.range(piece, i, i + taken - 1); // empty, and so not shown, when nothing is taken
            if (matchHere(r + 2, i + taken)) return true;
        }
        if (fewest > 0) {
            text.range(piece, i, i - 1); // + never tries taking none, so its range is still showing
        }
        return false;
    }

    public boolean matches() {
        boolean found = matchHere(0, 0);
        regex.pointer("r", -1);
        text.pointer("i", -1);
        if (found) {
            text.range("match", 0, text.size() - 1);
            t.note("It matches, after " + calls + " calls");
        } else {
            t.note("Every choice has been tried, in " + calls + " calls: no match");
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        TracedText regex = t.text("regex", input.get("regex").asString());
        TracedText text = t.text("text", input.get("text").asString());
        new BacktrackingRegex(regex, text, t).matches();
    }
}
