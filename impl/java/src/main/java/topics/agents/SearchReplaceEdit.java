// Edit formats, search and replace: an agent changes a file by naming a piece of text that is in
// it and the text to put in its place. The edit is applied only if the search text occurs exactly
// once: no match means the file is not what the agent thinks it is, and two matches leave it unclear
// which one was meant.
//
// No language model runs here: the edits are scripted, where a real agent's model would write them.
package topics.agents;

import algoviz.Json;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SearchReplaceEdit {
    private SearchReplaceEdit() {}

    public record Edit(String search, String replace) {}

    /** Where the search text occurs in the file. Stops at the second match: two is already too many. */
    public static List<Integer> findMatches(TracedText file, TracedText search) {
        int n = file.size();
        int m = search.size();
        List<Integer> matches = new ArrayList<>();
        for (int start = 0; start + m <= n; start++) {
            search.align(file, start);
            int matched = 0;
            while (matched < m && file.equal(start + matched, search, matched)) {
                matched++;
            }
            if (matched == m) {
                matches.add(start);
                if (matches.size() == 2) {
                    break;
                }
            }
        }
        return matches;
    }

    /**
     * Replace the one occurrence of the search text. Return where it matched (at most two places
     * are reported); the file changes only if that is exactly one place.
     */
    public static List<Integer> applyEdit(TracedText file, TracedText search, String replacement) {
        List<Integer> matches = findMatches(file, search);
        if (matches.size() == 1) {
            int at = matches.get(0);
            search.align(file, at);
            file.splice(at, search.size(), replacement);
            for (int i = at; i < at + replacement.length(); i++) {
                file.mark(i, "done");
            }
        }
        return matches;
    }

    /**
     * Apply the edits one after another, each to the file the earlier ones left. Return the number
     * of matches each edit found (2 stands for two or more).
     */
    public static List<Integer> applyAll(TracedText file, List<Edit> edits, Tracer t) {
        TracedText search = t.text("search", "");
        TracedText replace = t.text("replace", "");
        List<Integer> counts = new ArrayList<>();
        int applied = 0;
        for (int k = 0; k < edits.size(); k++) {
            Edit edit = edits.get(k);
            if (!counts.isEmpty() && counts.get(counts.size() - 1) == 2) {
                file.range("first match", 0, -1); // the refused edit's two matches are no longer shown
                file.range("second match", 0, -1);
            }
            search.splice(0, search.size(), edit.search());
            replace.splice(0, replace.size(), edit.replace());
            List<Integer> matches = applyEdit(file, search, edit.replace());
            String name = "edit " + (k + 1);
            if (matches.size() == 1) {
                applied++;
                t.set(name, "applied at position " + matches.get(0));
            } else if (matches.isEmpty()) {
                t.set(name, "refused, no match");
                t.note("Edit " + (k + 1) + ": the search text is nowhere in the file. The file is not what the edit "
                        + "was written against, so the edit is refused and nothing changes");
            } else {
                file.range("first match", matches.get(0), matches.get(0) + search.size() - 1);
                file.range("second match", matches.get(1), matches.get(1) + search.size() - 1);
                t.set(name, "refused, more than one match");
                t.note("Edit " + (k + 1) + ": the search text matches at position " + matches.get(0) + " and again at "
                        + matches.get(1) + ", and nothing says which was meant. The edit is refused and nothing changes");
            }
            counts.add(matches.size());
            t.set("edits applied", applied + " of " + (k + 1));
        }
        return counts;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Replaced");
        TracedText file = t.text("file", input.get("file").asString());
        List<Edit> edits = new ArrayList<>();
        for (Json item : input.get("edits").asList()) {
            edits.add(new Edit(item.get("search").asString(), item.get("replace").asString()));
        }
        applyAll(file, edits, t);
    }
}
