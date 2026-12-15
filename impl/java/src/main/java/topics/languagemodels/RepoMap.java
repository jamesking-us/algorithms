// Repo map: choose which files of a repository to outline for the model. Files are nodes and an
// edge runs from a file to each file it refers to. Rank the files by personalised PageRank, a walk
// along the references that keeps restarting at the files in the conversation, then take outlines in
// rank order until the token budget is full.
//
// No language model runs here. The graph and the outlines are scripted, and a token is a word.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class RepoMap {
    private RepoMap() {}

    private static final double DAMPING = 0.85; // the share of a file's rank that follows its references; the rest restarts
    private static final double TOLERANCE = 0.0001; // stop when a round changes the ranks by less than this in total
    private static final int MAX_ROUNDS = 100;
    private static final int SHOWN_ROUNDS = 2; // rounds recorded in full before the trace skips ahead
    private static final double CHAT_WEIGHT = 50.0; // extra restart weight for a file in the conversation; every file has 1 to begin with

    public record Conversation(String name, List<Integer> files) {}

    /** Tokens of an outline, counting a token as a word. */
    public static int countWords(String text) {
        int count = 0;
        for (String word : text.split(" ")) {
            if (!word.isEmpty()) {
                count++;
            }
        }
        return count;
    }

    /** Where the walk restarts: mostly at the conversation's files, evenly everywhere without any. */
    public static double[] restartWeights(int n, List<Integer> conversation) {
        double[] weight = new double[n];
        Arrays.fill(weight, 1.0);
        for (int f : conversation) {
            weight[f] += CHAT_WEIGHT;
        }
        double total = 0.0;
        for (int f = 0; f < n; f++) {
            total += weight[f];
        }
        for (int f = 0; f < n; f++) {
            weight[f] = weight[f] / total;
        }
        return weight;
    }

    /** Rank every file. The ranks are positive and add up to 1. */
    public static double[] personalisedPagerank(TracedGraph g, double[] restart, Tracer t) {
        int n = g.size();
        List<List<Integer>> links = new ArrayList<>(); // the files each file refers to
        for (int u = 0; u < n; u++) {
            links.add(new ArrayList<>());
        }
        for (TracedGraph.Edge e : g.edges()) {
            links.get(e.u()).add(e.v());
        }
        double[] rank = restart.clone();
        for (int u = 0; u < n; u++) {
            g.setValue(u, rank[u]);
        }
        int rounds = 0;
        double change = 1.0;
        while (change >= TOLERANCE && rounds < MAX_ROUNDS) {
            rounds++;
            if (rounds == SHOWN_ROUNDS + 1) {
                t.note("Each round moves less than the one before. The trace skips ahead to the round where the ranks settle");
                t.pause();
            }
            double stranded = 0.0; // rank held by files that refer to nothing
            for (int u = 0; u < n; u++) {
                if (links.get(u).isEmpty()) {
                    stranded += rank[u];
                }
            }
            double[] newRank = new double[n];
            for (int v = 0; v < n; v++) {
                newRank[v] = (1.0 - DAMPING) * restart[v] + DAMPING * stranded * restart[v];
            }
            for (int u = 0; u < n; u++) {
                if (!links.get(u).isEmpty()) {
                    double gift = DAMPING * rank[u] / links.get(u).size();
                    for (int v : links.get(u)) {
                        newRank[v] += gift;
                    }
                }
            }
            change = 0.0;
            for (int u = 0; u < n; u++) {
                change += Math.abs(newRank[u] - rank[u]);
                rank[u] = newRank[u];
                g.setValue(u, rank[u]);
            }
        }
        t.resume();
        if (rounds > SHOWN_ROUNDS) {
            for (int u = 0; u < n; u++) {
                g.setValue(u, rank[u]);
            }
        }
        return rank;
    }

    /** The files from highest rank to lowest, earlier file first among equals. */
    public static List<Integer> byRank(double[] rank) {
        List<Integer> order = new ArrayList<>();
        for (int f = 0; f < rank.length; f++) {
            int at = order.size();
            while (at > 0 && rank[order.get(at - 1)] < rank[f]) {
                at--;
            }
            order.add(at, f);
        }
        return order;
    }

    /** For each conversation in turn, the files whose outlines go in the map, best first. */
    public static List<List<Integer>> buildMaps(TracedGraph g, List<String> outlines, int budget,
            List<Conversation> conversations, Tracer t) {
        int n = g.size();
        List<Integer> tokens = new ArrayList<>();
        for (String outline : outlines) {
            tokens.add(countWords(outline));
        }
        List<String> labels = new ArrayList<>();
        for (int f = 0; f < n; f++) {
            labels.add(g.label(f));
        }
        List<String> names = new ArrayList<>();
        for (Conversation conversation : conversations) {
            names.add(conversation.name());
        }
        TracedGrid ranks = t.table("rank in thousandths", labels, names);
        TracedGrid repoMap = t.table("repo map", List.of(), List.of("conversation", "tokens", "total"));
        t.set("token budget", budget);
        List<List<Integer>> maps = new ArrayList<>();
        for (int c = 0; c < conversations.size(); c++) {
            List<Integer> files = conversations.get(c).files();
            if (c > 0) {
                for (int f = 0; f < n; f++) {
                    g.markNode(f, "idle");
                }
            }
            t.set("conversation", conversations.get(c).name());
            for (int f : files) {
                g.markNode(f, "target");
                ranks.mark(f, c, "target");
            }
            double[] rank = personalisedPagerank(g, restartWeights(n, files), t);
            for (int f = 0; f < n; f++) {
                ranks.set(f, c, (int) (rank[f] * 1000.0 + 0.5));
            }

            // Take outlines in rank order until the next one does not fit.
            List<Integer> chosen = new ArrayList<>();
            int used = 0;
            for (int f : byRank(rank)) {
                if (files.contains(f)) {
                    continue; // the model already has the whole file
                }
                if (used + tokens.get(f) > budget) {
                    g.markNode(f, "rejected");
                    ranks.mark(f, c, "rejected");
                    t.note(g.label(f) + " is next by rank, but its " + tokens.get(f) + " tokens would take the map past "
                            + "the budget of " + budget + ": the map is full at " + used);
                    break;
                }
                used += tokens.get(f);
                chosen.add(f);
                g.markNode(f, "done");
                ranks.mark(f, c, "done");
                int row = repoMap.addRow(outlines.get(f));
                repoMap.set(row, 0, c + 1);
                repoMap.set(row, 1, tokens.get(f));
                repoMap.set(row, 2, used);
            }
            t.set("map tokens", used);
            maps.add(chosen);
        }
        return maps;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "In the conversation");
        t.legend("done", "In the map");
        t.legend("rejected", "Does not fit");
        TracedGraph g = t.graph("repo", input.get("graph"));
        List<String> outlines = new ArrayList<>();
        for (Json outline : input.get("outlines").asList()) {
            outlines.add(outline.asString());
        }
        List<Conversation> conversations = new ArrayList<>();
        for (Json item : input.get("conversations").asList()) {
            List<Integer> files = new ArrayList<>();
            for (Json f : item.get("files").asList()) {
                files.add(f.asInt());
            }
            conversations.add(new Conversation(item.get("name").asString(), files));
        }
        buildMaps(g, outlines, input.get("budget").asInt(), conversations, t);
    }
}
