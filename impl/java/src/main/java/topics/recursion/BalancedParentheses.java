// Generating balanced parentheses: every string of n pairs, by backtracking on two counts.
//
// Add "(" while fewer than n have been opened, and ")" while fewer have been closed than opened.
// With `prune` false the second rule becomes "while fewer than n have been closed", and every
// complete string has to be checked at the end instead.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BalancedParentheses {
    private final int n;
    private final boolean prune;
    private final TracedText prefix; // the string built so far, edited in place
    private final TracedNodes tree; // one node per prefix tried: "(" to the left, ")" to the right
    private final Tracer t;
    private final List<String> found = new ArrayList<>();

    private BalancedParentheses(int n, boolean prune, TracedText prefix, TracedNodes tree, Tracer t) {
        this.n = n;
        this.prune = prune;
        this.prefix = prefix;
        this.tree = tree;
        this.t = t;
    }

    private void generate(TracedNode node, int opened, int closed) {
        t.enter("generate", "open", opened, "close", closed);
        if (opened + closed == 2 * n) {
            if (prune || balanced()) {
                node.mark("done");
                found.add(prefix.toString());
                t.set("found", found.size());
            } else {
                node.mark("rejected");
            }
            t.exit();
            return;
        }
        if (opened < n) {
            extend(node, '(', opened + 1, closed);
        }
        int limit = prune ? opened : n;
        if (closed < limit) {
            extend(node, ')', opened, closed + 1);
        }
        t.exit();
    }

    /** Append the bracket, explore everything that follows it, then take it off again. */
    private void extend(TracedNode node, char bracket, int opened, int closed) {
        TracedNode child = tree.create(0, String.valueOf(bracket));
        if (bracket == '(') {
            node.setLeft(child);
        } else {
            node.setRight(child);
        }
        prefix.append(String.valueOf(bracket));
        generate(child, opened, closed);
        prefix.remove(prefix.size() - 1); // backtrack
    }

    /** Read the string left to right: is no ")" ever without an earlier "(" to match? */
    private boolean balanced() {
        int depth = 0;
        for (int i = 0; i < prefix.size(); i++) {
            depth += prefix.get(i) == '(' ? 1 : -1;
            if (depth < 0) {
                return false;
            }
        }
        return true;
    }

    /** Every balanced string of n pairs of parentheses, in lexicographic order ("(" before ")"). */
    public static List<String> solve(int n, boolean prune, Tracer t) {
        TracedText prefix = t.text("prefix", "");
        TracedNodes tree = t.nodes("choices", "tree");
        BalancedParentheses generator = new BalancedParentheses(n, prune, prefix, tree, t);
        generator.generate(tree.create(0, "*"), 0, 0);
        return generator.found;
    }

    public static void run(Json input, Tracer t) {
        boolean prune = !input.has("prune") || input.get("prune").asBoolean();
        solve(input.get("n").asInt(), prune, t);
    }
}
