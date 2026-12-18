// Trigram index for code search: to find a string in many files without reading them all, index every
// file by the three-character pieces (trigrams) it contains. Each trigram has a posting list: the files it
// occurs in. A file that contains the query must contain every trigram of the query, so intersecting those
// posting lists gives the only files that can match. They are candidates, not answers: each is then read
// to confirm, because the trigrams may all be there without being next to each other.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class TrigramCodeSearch {
    private TrigramCodeSearch() {}

    /** What a search returns: the candidates the index gives and, of those, the files that really match. */
    public record Found(List<Integer> candidates, List<Integer> matches) {}

    /** The distinct three-character pieces of a text, in order of first appearance. */
    public static List<String> trigrams(String text) {
        List<String> found = new ArrayList<>();
        for (int i = 0; i + 3 <= text.length(); i++) {
            String piece = text.substring(i, i + 3);
            if (!found.contains(piece)) {
                found.add(piece);
            }
        }
        return found;
    }

    /** The posting list of every trigram: the numbers of the files that contain it, ascending. */
    public static Map<String, List<Integer>> buildIndex(List<String> contents) {
        Map<String, List<Integer>> index = new HashMap<>();
        for (int file = 0; file < contents.size(); file++) {
            for (String piece : trigrams(contents.get(file))) {
                index.computeIfAbsent(piece, key -> new ArrayList<>()).add(file);
            }
        }
        return index;
    }

    /** The numbers in both of two ascending lists, found by walking the two together. */
    public static List<Integer> intersect(List<Integer> a, List<Integer> b) {
        List<Integer> both = new ArrayList<>();
        int i = 0;
        int j = 0;
        while (i < a.size() && j < b.size()) {
            int left = a.get(i);
            int right = b.get(j);
            if (left == right) {
                both.add(left);
                i++;
                j++;
            } else if (left < right) {
                i++;
            } else {
                j++;
            }
        }
        return both;
    }

    /** Find the files that contain the query. */
    public static Found search(String query, List<String> contents, Map<String, List<Integer>> index,
            TracedGrid lists, TracedGrid files, Tracer t) {
        List<Integer> candidates = new ArrayList<>(); // without a trigram to look up, every file is a candidate
        for (int file = 0; file < contents.size(); file++) {
            candidates.add(file);
        }
        t.set("candidates", candidates.size());
        for (String piece : trigrams(query)) {
            int row = lists.addRow("\"" + piece + "\"");
            List<Integer> posting = index.getOrDefault(piece, List.of());
            for (int file : posting) {
                lists.setText(row, file, "x");
            }
            candidates = intersect(candidates, posting);
            for (int file : candidates) {
                lists.mark(row, file, "frontier");
            }
            t.set("candidates", candidates.size());
            if (candidates.isEmpty()) {
                break; // no file has every trigram so far: nothing can match
            }
        }
        List<Integer> matches = new ArrayList<>();
        int scanned = 0;
        t.set("files read", scanned);
        for (int file : candidates) { // confirm each candidate by reading it
            files.mark(file, 0, "active");
            scanned++;
            t.set("files read", scanned);
            if (contents.get(file).contains(query)) {
                matches.add(file);
                files.setText(file, 0, "yes");
                files.mark(file, 0, "done");
            } else {
                files.setText(file, 0, "no");
                files.mark(file, 0, "path");
            }
        }
        return new Found(candidates, matches);
    }

    private static List<String> strings(Json list) {
        List<String> out = new ArrayList<>();
        for (Json item : list.asList()) {
            out.add(item.asString());
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Still a candidate");
        t.legend("active", "Being read");
        t.legend("done", "Contains the query");
        t.legend("path", "Read for nothing");
        List<String> names = strings(input.get("names"));
        List<String> contents = strings(input.get("contents"));
        String query = input.get("query").asString();
        Map<String, List<Integer>> index = buildIndex(contents);
        t.set("query", "\"" + query + "\"");
        t.set("trigrams in the index", index.size());
        List<String> rows = new ArrayList<>();
        for (int f = 0; f < names.size(); f++) {
            rows.add(names.get(f) + ": " + contents.get(f));
        }
        TracedGrid files = t.table("files", rows, List.of("match"));
        TracedGrid lists = t.table("posting lists", List.of(), names);
        if (query.length() < 3) {
            t.note("The query is shorter than three characters and so has no trigram: the index cannot rule out "
                    + "any file, and every file must be read");
        }
        Found found = search(query, contents, index, lists, files, t);
        int candidates = found.candidates().size();
        int matches = found.matches().size();
        if (query.length() >= 3 && matches < candidates) {
            t.note((candidates - matches) + " of the " + candidates + " candidates had every trigram of the query "
                    + "but not the query: the trigrams were there, just not side by side");
        }
        t.note(matches + " of " + names.size() + " files match, found by reading " + candidates + " of them");
    }
}
