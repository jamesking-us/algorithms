// Log template mining with a Drain-style parse tree. Each log line is split into tokens and routed
// down a tree of fixed depth: first by its number of tokens, then by its first few tokens (a token
// holding a digit is routed as the wildcard <*>, since it is probably a variable). The leaf it reaches
// holds a short list of templates of that length. The line joins the most similar template if the share
// of positions where the two agree reaches a threshold, and every position where they differ becomes
// <*>; otherwise the line starts a new template. Wildcards in a template count as neither agreeing nor
// differing, as in the original algorithm.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedSymbolList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.Objects;

public final class LogTemplateMining {
    private LogTemplateMining() {}

    private static final String WILDCARD = "<*>";
    private static final int LINE = 0, TEMPLATE = 1; // the rows of the comparison table

    static boolean hasDigit(String token) {
        for (int i = 0; i < token.length(); i++) {
            if (token.charAt(i) >= '0' && token.charAt(i) <= '9') {
                return true;
            }
        }
        return false;
    }

    static List<String> split(String line) {
        List<String> tokens = new ArrayList<>();
        for (String token : line.split(" ")) {
            if (!token.isEmpty()) {
                tokens.add(token);
            }
        }
        return tokens;
    }

    /** How many positions agree, and how many of the template's tokens are wildcards. */
    static int[] similarity(List<String> template, List<String> tokens) {
        int same = 0, wildcards = 0;
        for (int k = 0; k < Math.min(template.size(), tokens.size()); k++) {
            if (template.get(k).equals(WILDCARD)) {
                wildcards++;
            } else if (template.get(k).equals(tokens.get(k))) {
                same++;
            }
        }
        return new int[] {same, wildcards};
    }

    static final class Miner {
        private final int depth; // how many leading tokens route a line
        private final int threshold; // in percent
        private final Tracer t;
        private final TracedGraph tree;
        private final int root;
        private final Map<Integer, Map<String, Integer>> children = new HashMap<>(); // tree node -> key -> child
        private final Map<Integer, List<Integer>> groups = new HashMap<>(); // leaf node -> the templates in it
        final List<List<String>> templates = new ArrayList<>();
        final List<Integer> counts = new ArrayList<>();
        private final List<Integer> templateNode = new ArrayList<>(); // the tree node drawn for each template
        private final TracedGrid compare;
        private final String[][] shown;
        private final String[][] marks;
        private final List<Integer> lit = new ArrayList<>(); // the tree nodes marked for the current line
        private boolean splitNoted;
        private String shownTemplate; // the template the variables show

        Miner(int depth, int threshold, int width, Tracer t) {
            this.depth = depth;
            this.threshold = threshold;
            this.t = t;
            tree = t.emptyGraph("parse tree", true, "layers-down");
            root = tree.addNode("root");
            children.put(root, new HashMap<>());
            List<String> columns = new ArrayList<>();
            for (int k = 0; k < width; k++) {
                columns.add(String.valueOf(k + 1));
            }
            compare = t.table("compare", List.of("line", "template"), columns);
            shown = new String[2][width];
            marks = new String[2][width];
            for (int row = 0; row < 2; row++) {
                Arrays.fill(shown[row], "");
                Arrays.fill(marks[row], "idle");
            }
        }

        /** Put tokens in one row of the comparison table, changing only cells that differ. */
        private void showRow(int row, List<String> tokens) {
            for (int k = 0; k < shown[row].length; k++) {
                String text = k < tokens.size() ? tokens.get(k) : "";
                if (!text.equals(shown[row][k])) {
                    if (text.isEmpty()) {
                        compare.clear(row, k);
                    } else {
                        compare.setText(row, k, text);
                    }
                    shown[row][k] = text;
                }
                if (text.isEmpty()) {
                    markCell(row, k, "idle");
                }
            }
        }

        /** Show template number (-1 for none) in the variables, if it changes. */
        private void showTemplate(int number) {
            String text = number < 0 ? null : "T" + (number + 1) + ": " + String.join(" ", templates.get(number));
            if (Objects.equals(text, shownTemplate)) {
                return;
            }
            t.set("template", text);
            shownTemplate = text;
        }

        private void markCell(int row, int k, String state) {
            if (!marks[row][k].equals(state)) {
                compare.mark(row, k, state);
                marks[row][k] = state;
            }
        }

        private void light(int node) {
            tree.markNode(node, "active");
            lit.add(node);
        }

        /** The child of a tree node under the key, made if it is new. */
        private int child(int node, String key) {
            Integer found = children.get(node).get(key);
            if (found != null) {
                return found;
            }
            int made = tree.addNode(key);
            tree.addEdge(node, made);
            children.get(node).put(key, made);
            children.put(made, new HashMap<>());
            return made;
        }

        /** Walk from the root to the leaf for these tokens, making nodes as needed. */
        private int route(List<String> tokens) {
            String key = "len " + tokens.size();
            if (!children.get(root).containsKey(key) && !templates.isEmpty()) {
                t.note("The first line with " + tokens.size() + " tokens: it can only join a template of the same length");
            }
            int node = child(root, key);
            light(node);
            for (int k = 0; k < depth && k < tokens.size(); k++) {
                String token = tokens.get(k);
                node = child(node, hasDigit(token) ? WILDCARD : token);
                light(node);
            }
            groups.putIfAbsent(node, new ArrayList<>());
            return node;
        }

        /** Parse one line and return the number of the template it joins. */
        int add(String line) {
            for (int node : lit) {
                tree.markNode(node, "idle");
            }
            lit.clear();
            List<String> tokens = split(line);
            int n = tokens.size();
            showRow(LINE, tokens);
            for (int k = 0; k < n; k++) {
                markCell(LINE, k, k < depth ? "active" : "idle");
            }
            int leaf = route(tokens);
            List<Integer> group = groups.get(leaf);
            if (group.isEmpty()) {
                showRow(TEMPLATE, List.of());
                showTemplate(-1);
                t.set("similarity", "no template in this leaf yet");
            }
            int best = -1, bestSame = -1, bestWildcards = -1;
            for (int number : group) {
                List<String> template = templates.get(number);
                showRow(TEMPLATE, template);
                showTemplate(number);
                for (int k = 0; k < template.size(); k++) {
                    if (template.get(k).equals(WILDCARD)) {
                        markCell(TEMPLATE, k, "frontier");
                    } else {
                        markCell(TEMPLATE, k, template.get(k).equals(tokens.get(k)) ? "done" : "rejected");
                    }
                }
                int[] sim = similarity(template, tokens);
                t.set("similarity", "T" + (number + 1) + ": " + sim[0] + "/" + n + " = " + (sim[0] * 100 / n) + "%");
                if (sim[0] > bestSame || (sim[0] == bestSame && sim[1] > bestWildcards)) {
                    best = number;
                    bestSame = sim[0];
                    bestWildcards = sim[1];
                }
            }
            if (best >= 0 && bestSame * 100 >= threshold * n) {
                counts.set(best, counts.get(best) + 1);
                List<String> template = templates.get(best);
                boolean changed = false;
                for (int k = 0; k < template.size(); k++) {
                    if (!template.get(k).equals(WILDCARD) && !template.get(k).equals(tokens.get(k))) {
                        template.set(k, WILDCARD);
                        changed = true;
                    }
                }
                if (changed) {
                    showRow(TEMPLATE, template);
                    for (int k = 0; k < template.size(); k++) {
                        if (template.get(k).equals(WILDCARD)) {
                            markCell(TEMPLATE, k, "frontier");
                        }
                    }
                    t.note("T" + (best + 1) + " absorbs the line: the positions that differ become " + WILDCARD);
                }
            } else {
                if (best >= 0 && !splitNoted) {
                    splitNoted = true;
                    t.note("No template in this leaf reaches " + threshold + "%: the line starts a new one");
                }
                best = templates.size();
                templates.add(new ArrayList<>(tokens));
                counts.add(1);
                group.add(best);
                int node = tree.addNode("T" + (best + 1));
                tree.addEdge(leaf, node);
                templateNode.add(node);
            }
            showTemplate(best);
            tree.setValue(templateNode.get(best), counts.get(best));
            light(templateNode.get(best));
            return best;
        }
    }

    /** Parse every line; return the template each line joined. */
    static List<Integer> mine(List<String> lines, int depth, int threshold, Tracer t) {
        int width = 0;
        for (String line : lines) {
            width = Math.max(width, split(line).size());
        }
        Miner miner = new Miner(depth, threshold, width, t);
        t.set("threshold", threshold + "%");
        List<Integer> joined = new ArrayList<>();
        for (int k = 0; k < lines.size(); k++) {
            t.set("line", (k + 1) + " of " + lines.size() + ": " + String.join(" ", split(lines.get(k))));
            joined.add(miner.add(lines.get(k)));
        }
        TracedSymbolList listing = t.symbolList("templates");
        for (int k = 0; k < miner.templates.size(); k++) {
            listing.append("T" + (k + 1) + " (" + miner.counts.get(k) + "): " + String.join(" ", miner.templates.get(k)));
        }
        t.note(lines.size() + " lines, " + miner.templates.size() + " templates at a threshold of " + threshold + "%");
        return joined;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Route");
        t.legend("done", "Agrees");
        t.legend("rejected", "Differs");
        t.legend("frontier", "Wildcard");
        List<String> lines = new ArrayList<>();
        for (Json line : input.get("lines").asList()) {
            lines.add(line.asString());
        }
        mine(lines, input.get("depth").asInt(), input.get("threshold").asInt(), t);
    }
}
