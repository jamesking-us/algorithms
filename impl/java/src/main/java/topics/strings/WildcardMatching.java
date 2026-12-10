// Wildcard matching: does a pattern with ? (any one character) and * (any run of characters) match the whole text?
//
// Two ways: a table of every prefix of the pattern against every prefix of the text, or one pass
// with two pointers that backs up to the last * whenever the characters disagree.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class WildcardMatching {
    private WildcardMatching() {}

    /** An empty label, then one label per character. */
    private static List<String> labels(String s) {
        List<String> out = new ArrayList<>();
        out.add("");
        for (char ch : s.toCharArray()) out.add(String.valueOf(ch));
        return out;
    }

    /** Row i, column j of the table is 1 if the first i characters of the pattern match the first j of the text. */
    public static boolean matchTable(TracedText text, TracedText pattern, Tracer t) {
        int n = text.size();
        int m = pattern.size();
        TracedGrid table = t.table("matches", labels(pattern.toString()), labels(text.toString()));
        table.set(0, 0, 1); // the empty pattern matches the empty text
        for (int j = 1; j <= n; j++) {
            table.set(0, j, 0); // and nothing longer
        }
        for (int i = 1; i <= m; i++) {
            char p = pattern.get(i - 1);
            for (int j = 0; j <= n; j++) {
                int value;
                if (p == '*') {
                    // The * matches nothing (the row above), or one more character than it did to the left.
                    int above = table.get(i - 1, j);
                    if (above == 1) {
                        value = 1;
                    } else if (j > 0) {
                        value = table.get(i, j - 1);
                    } else {
                        value = 0;
                    }
                } else if (j == 0) {
                    value = 0; // a ? or a letter needs a character
                } else if (p == '?' || text.equal(j - 1, pattern, i - 1)) {
                    value = table.get(i - 1, j - 1); // this character matches: the rest must match without it
                } else {
                    value = 0;
                }
                table.set(i, j, value);
            }
        }
        boolean matched = table.value(m, n) == 1;
        if (matched) {
            traceBack(table, pattern, text);
        } else {
            table.mark(m, n, "rejected");
        }
        return matched;
    }

    /** Follow one way the pattern matches back from the corner, marking the cells it passes through. */
    public static void traceBack(TracedGrid table, TracedText pattern, TracedText text) {
        int i = pattern.size();
        int j = text.size();
        table.mark(i, j, "path");
        while (i > 0 || j > 0) {
            if (i > 0 && pattern.peek(i - 1) == '*') {
                if (j > 0 && table.value(i, j - 1) == 1) {
                    text.mark(j - 1, "visited"); // swallowed by the *
                    j--;
                } else {
                    i--;
                }
            } else {
                text.mark(j - 1, "done"); // matched by a letter or a ?
                i--;
                j--;
            }
            table.mark(i, j, "path");
        }
    }

    /** Match characters left to right. On a mismatch, let the last * swallow one more character and retry after it. */
    public static boolean matchGreedy(TracedText text, TracedText pattern, Tracer t) {
        int n = text.size();
        int m = pattern.size();
        int i = 0; // the next character of the text
        int j = 0; // the next character of the pattern
        int star = -1; // where the last * seen in the pattern is, or -1
        int starFrom = 0; // where in the text that * begins
        int resume = 0; // where in the text the pattern after the * starts: the * swallowed the characters between
        while (i < n) {
            text.pointer("i", i);
            pattern.pointer("j", j);
            char p = j < m ? pattern.get(j) : '\0';
            if (p == '*') {
                if (resume > starFrom) {
                    text.range("star span", 0, -1); // the earlier * is settled
                }
                star = j; // try the * on nothing first
                starFrom = i;
                resume = i;
                pattern.pointer("star", star);
                j++;
            } else if (p != '\0' && (p == '?' || text.equal(i, pattern, j))) {
                i++;
                j++;
            } else if (star >= 0) {
                // Back up: the last * swallows one more character, and the pattern after it starts again there.
                resume++;
                text.range("star span", starFrom, resume - 1);
                i = resume;
                j = star + 1;
            } else {
                t.note("Text position " + i + " cannot be matched and there is no * to fall back on");
                break;
            }
        }
        if (i == n) {
            while (j < m && pattern.get(j) == '*') {
                j++; // a * left at the end matches nothing
            }
        }
        text.pointer("i", -1);
        pattern.pointer("j", j < m ? j : -1);
        return i == n && j == m;
    }

    public static void run(Json input, Tracer t) {
        TracedText text = t.text("text", input.get("text").asString());
        TracedText pattern = t.text("pattern", input.get("pattern").asString());
        boolean matched;
        if (input.get("method").asString().equals("table")) {
            t.legend("visited", "Swallowed by *");
            t.legend("done", "Matched");
            matched = matchTable(text, pattern, t);
        } else {
            matched = matchGreedy(text, pattern, t);
        }
        t.set("match", matched ? "yes" : "no");
    }
}
