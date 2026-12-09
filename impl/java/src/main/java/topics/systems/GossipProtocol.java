// Gossip (epidemic) protocol: a rumour starts at one node. In every round each node that is still
// spreading it tells a few neighbours chosen at random (push); in pull mode every node that has not
// heard it asks a random neighbour. Nobody coordinates, yet on a well-connected network the rumour
// reaches everyone in a number of rounds that grows like the logarithm of the size.
package topics.systems;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGraph;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class GossipProtocol {
    private GossipProtocol() {}

    /**
     * Spread a rumour from source and return the round in which each node heard it (-1 if never).
     * mode is "push", "pull" or "push-pull". Each spreader pushes to fanout random neighbours a round;
     * with stop > 0, a spreader that finds it told someone who already knew loses interest with
     * probability 1 / stop.
     */
    public static int[] gossip(TracedGraph g, Tracer t, long seed, int source, String mode, int fanout, int stop,
            int maxRounds) {
        int n = g.size();
        List<List<Integer>> neighbours = new ArrayList<>();
        for (int u = 0; u < n; u++) {
            neighbours.add(new ArrayList<>());
        }
        for (TracedGraph.Edge e : g.edges()) {
            neighbours.get(e.u()).add(e.v());
            neighbours.get(e.v()).add(e.u());
        }
        Prng prng = new Prng(seed);
        boolean push = !mode.equals("pull");
        boolean pull = !mode.equals("push");
        int[] heard = new int[n]; // the round each node heard the rumour
        Arrays.fill(heard, -1);
        boolean[] spreading = new boolean[n];
        TracedPlot chart = t.plot("informed", List.of("informed"), "round", "nodes");

        heard[source] = 0;
        spreading[source] = true;
        g.markNode(source, "done");
        g.setValue(source, 0);
        int informed = 1;
        chart.add("informed", 0, informed);
        int rounds = 0;
        while (informed < n && rounds < maxRounds) {
            boolean anyone = false;
            for (int u = 0; u < n; u++) {
                anyone = anyone || spreading[u];
            }
            if (!pull && !anyone) {
                break; // nobody is telling the rumour any more
            }
            rounds++;
            t.set("round", rounds);
            List<Integer> told = new ArrayList<>(); // nodes that heard it this round; they spread it from the next round on
            if (push) {
                for (int u = 0; u < n; u++) {
                    List<Integer> mine = neighbours.get(u);
                    if (!spreading[u] || mine.isEmpty()) {
                        continue;
                    }
                    for (int k = 0; k < fanout; k++) {
                        int v = mine.get(prng.nextInt(mine.size()));
                        g.inspect(u, v);
                        if (heard[v] == -1) {
                            heard[v] = rounds;
                            told.add(v);
                            g.markEdge(u, v, "tree");
                            g.markNode(v, "frontier");
                            g.setValue(v, rounds);
                        } else if (stop > 0 && prng.nextInt(stop) == 0) {
                            spreading[u] = false; // it already knew: lose interest
                            g.markNode(u, "visited");
                            break;
                        }
                    }
                }
            }
            if (pull) {
                for (int v = 0; v < n; v++) {
                    List<Integer> mine = neighbours.get(v);
                    if (heard[v] != -1 || mine.isEmpty()) {
                        continue;
                    }
                    int u = mine.get(prng.nextInt(mine.size()));
                    g.inspect(v, u);
                    if (heard[u] != -1 && heard[u] < rounds) { // u knew before this round began
                        heard[v] = rounds;
                        told.add(v);
                        g.markEdge(u, v, "tree");
                        g.markNode(v, "frontier");
                        g.setValue(v, rounds);
                    }
                }
            }
            for (int v : told) {
                spreading[v] = true;
                g.markNode(v, "done");
            }
            informed += told.size();
            chart.add("informed", rounds, informed);
        }

        if (informed == n) {
            t.note("Every node has heard the rumour after " + rounds + " rounds");
        } else {
            t.note((n - informed) + " of " + n + " nodes have not heard the rumour");
        }
        return heard;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Informed");
        t.legend("frontier", "Just heard");
        t.legend("visited", "Lost interest");
        t.legend("tree", "Told");
        TracedGraph g = t.graph("network", input.get("graph"));
        gossip(g, t, input.get("seed").asLong(), input.get("source").asInt(), input.get("mode").asString(),
                input.get("fanout").asInt(), input.get("stop").asInt(), input.get("max_rounds").asInt());
    }
}
