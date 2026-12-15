// Routing: classify each incoming request and send it to the handler that specialises in its kind. The
// classifier here is a stand-in for a model: it counts how many of the request's words are on each
// route's keyword list, picks the highest count, and falls back to a default route when no count
// reaches a threshold. Costs are illustrative.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Routing {
    private Routing() {}

    private static final int ROUTER = 0; // node 0 of the graph; nodes 1 .. m are the routes, and the last node is the default

    /** The node chosen for each request, and the total cost. */
    public record Routed(List<Integer> chosen, int cost) {}

    private static List<String> split(String text) {
        List<String> words = new ArrayList<>();
        for (String word : text.split(" ")) {
            if (!word.isEmpty()) {
                words.add(word);
            }
        }
        return words;
    }

    /** How many of the words are keywords of a route. This is the whole of the stand-in classifier. */
    public static int keywordScore(List<String> words, List<String> keywords) {
        int score = 0;
        for (String word : words) {
            if (keywords.contains(word)) {
                score++;
            }
        }
        return score;
    }

    /**
     * Route every request. keywords.get(r) belongs to route node r + 1, costs[v] is what the handler at
     * node v charges for one request, and expected[i] is the node request i was meant for.
     */
    public static Routed routeRequests(TracedGraph g, TracedGrid scores, Tracer t, List<List<String>> keywords, int[] costs,
            int minScore, List<String> requests, int[] expected) {
        int m = keywords.size();
        int fallback = m + 1;
        int[] handled = new int[m + 2];
        List<Integer> chosen = new ArrayList<>();
        int cost = 0;
        int wrong = 0;
        int last = -1;
        for (int i = 0; i < requests.size(); i++) {
            if (last >= 0) {
                g.markNode(last, "visited");
            }
            int row = scores.addRow(requests.get(i));
            List<String> words = split(requests.get(i));
            int best = fallback;
            int bestScore = 0;
            for (int r = 0; r < m; r++) {
                g.inspect(ROUTER, r + 1);
                int score = keywordScore(words, keywords.get(r));
                scores.set(row, r, score);
                if (score > bestScore) { // a tie stays with the earlier route
                    bestScore = score;
                    best = r + 1;
                }
            }
            if (bestScore < minScore) {
                best = fallback; // too little evidence for any route
            }
            g.markEdge(ROUTER, best, "path");
            g.markNode(best, "active");
            scores.mark(row, best - 1, "path");
            handled[best]++;
            g.setValue(best, handled[best]);
            cost += costs[best];
            t.set("cost", cost);
            if (best != expected[i]) {
                wrong++;
                scores.mark(row, best - 1, "rejected");
                t.note("Misrouted: this request was meant for " + g.label(expected[i]) + ", but the count sends it to "
                        + g.label(best));
            }
            chosen.add(best);
            last = best;
        }
        int dearest = 0;
        for (int v = 1; v <= m + 1; v++) {
            dearest = Math.max(dearest, costs[v]);
        }
        t.note((requests.size() - wrong) + " of " + requests.size()
                + " requests reached the handler they were meant for. The cost is " + cost
                + "; sending every request to the dearest handler would cost " + requests.size() * dearest);
        return new Routed(chosen, cost);
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Chosen route");
        t.legend("active", "Handling");
        t.legend("visited", "Has handled");
        t.legend("rejected", "Misrouted");
        TracedGraph g = t.graph("routes", input.get("graph"));
        List<String> columns = new ArrayList<>();
        for (int v = 1; v < g.size(); v++) {
            columns.add(g.label(v));
        }
        TracedGrid scores = t.table("scores", List.of(), columns);
        List<List<String>> keywords = new ArrayList<>();
        for (Json list : input.get("keywords").asList()) {
            List<String> words = new ArrayList<>();
            for (Json word : list.asList()) {
                words.add(word.asString());
            }
            keywords.add(words);
        }
        List<Json> items = input.get("requests").asList();
        List<String> requests = new ArrayList<>();
        int[] expected = new int[items.size()];
        for (int i = 0; i < items.size(); i++) {
            requests.add(items.get(i).get("text").asString());
            expected[i] = items.get(i).get("expected").asInt();
        }
        routeRequests(g, scores, t, keywords, input.get("costs").asIntArray(), input.get("min_score").asInt(), requests, expected);
    }
}
