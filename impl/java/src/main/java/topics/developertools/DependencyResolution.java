// Dependency resolution: choose one version of every package that is needed so that each range
// written by a chosen version is met. Backtracking does it: take the next package something needs, try its
// versions newest first, and go back when none fits. Conflict learning makes it bearable: at a dead end,
// write down which earlier choices caused it. Those choices can never appear together in a solution, so
// the search jumps straight back to one of them and never walks into the same dead end again.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class DependencyResolution {
    private DependencyResolution() {}

    /** One need of a version: a package, and the lowest and highest version of it that is accepted. */
    public record Need(int pkg, int lowest, int highest) {}

    /** A choice: a package and the place of one of its versions. */
    public record Choice(int pkg, int place) {}

    /**
     * What can be installed: packages, their versions (newest first), and for each version the packages it
     * needs, each with the lowest and highest version it accepts.
     */
    public static final class Registry {
        final List<String> names = new ArrayList<>();
        final List<List<Integer>> versions = new ArrayList<>();
        final List<List<List<Need>>> needs = new ArrayList<>(); // needs[p][i]: what version number i of package p needs

        public Registry(Json packages) {
            for (Json entry : packages.asList()) {
                names.add(entry.get("name").asString());
            }
            for (Json entry : packages.asList()) {
                List<Integer> listed = new ArrayList<>();
                List<List<Need>> wanted = new ArrayList<>();
                for (Json release : entry.get("versions").asList()) {
                    List<Need> wants = new ArrayList<>();
                    for (Json need : release.get("needs").asList()) {
                        wants.add(new Need(names.indexOf(need.get(0).asString()), need.get(1).asInt(),
                                need.get(2).asInt()));
                    }
                    int version = release.get("version").asInt();
                    int at = 0; // keep the versions in falling order: an insertion sort
                    while (at < listed.size() && listed.get(at) > version) {
                        at++;
                    }
                    listed.add(at, version);
                    wanted.add(at, wants);
                }
                versions.add(listed);
                needs.add(wanted);
            }
        }

        public int size() {
            return names.size();
        }

        public String name(int p) {
            return names.get(p);
        }

        /** How many versions package p has. */
        public int count(int p) {
            return versions.get(p).size();
        }

        public int version(int p, int i) {
            return versions.get(p).get(i);
        }

        public List<Need> needs(int p, int i) {
            return needs.get(p).get(i);
        }

        public int newest() {
            int best = 0;
            for (List<Integer> listed : versions) {
                best = Math.max(best, listed.get(0));
            }
            return best;
        }
    }

    public static final class Resolver {
        private final Registry registry;
        private final boolean learn;
        private final TracedGrid table;
        private final TracedGrid learned; // null when nothing is learned
        private final Tracer t;
        private final int[] chosen; // for each package the place of its chosen version, or -1
        private final List<Integer> order = new ArrayList<>(); // the packages in the order they were chosen
        private final List<List<Choice>> conflicts = new ArrayList<>(); // learned: choices that cannot all be made together
        private final List<Integer> used = new ArrayList<>(); // how often each learned conflict has ruled a version out
        private int attempts = 0;

        public Resolver(Registry registry, boolean learn, TracedGrid table, TracedGrid learned, Tracer t) {
            this.registry = registry;
            this.learn = learn;
            this.table = table;
            this.learned = learned;
            this.t = t;
            this.chosen = new int[registry.size()];
            Arrays.fill(chosen, -1);
        }

        public int attempts() {
            return attempts;
        }

        public List<Integer> order() {
            return order;
        }

        /** The column of the table that shows version number i of a package. */
        private int column(int p, int i) {
            return registry.newest() - registry.version(p, i);
        }

        public int version(int p) {
            return registry.version(p, chosen[p]);
        }

        /**
         * The first package that a chosen version needs and that has no version chosen yet, and the package
         * that needs it; (-1, -1) when every need is met. The first package of all is the root.
         */
        private int[] nextNeeded() {
            if (order.isEmpty()) {
                return new int[] {0, -1};
            }
            for (int q : order) {
                for (Need need : registry.needs(q, chosen[q])) {
                    if (chosen[need.pkg()] < 0) {
                        return new int[] {need.pkg(), q};
                    }
                }
            }
            return new int[] {-1, -1};
        }

        /**
         * A chosen package whose range version i of package p breaks, or that breaks a range of that
         * version; -1 if it fits with every choice made so far.
         */
        private int clash(int p, int i) {
            int v = registry.version(p, i);
            for (int q : order) {
                for (Need need : registry.needs(q, chosen[q])) {
                    if (need.pkg() == p && (v < need.lowest() || v > need.highest())) {
                        return q;
                    }
                }
                for (Need need : registry.needs(p, i)) {
                    if (need.pkg() == q && (version(q) < need.lowest() || version(q) > need.highest())) {
                        return q;
                    }
                }
            }
            return -1;
        }

        /** A learned conflict that choosing version i of package p would complete, or -1. */
        private int ruledOut(int p, int i) {
            for (int k = 0; k < conflicts.size(); k++) {
                boolean complete = true;
                for (Choice choice : conflicts.get(k)) {
                    boolean made = choice.pkg() == p ? choice.place() == i : chosen[choice.pkg()] == choice.place();
                    if (!made) {
                        complete = false;
                    }
                }
                if (complete) {
                    return k;
                }
            }
            return -1;
        }

        /** Record that the choices blamed leave package p without a version. */
        private void learnConflict(boolean[] blame, int p) {
            List<Choice> conflict = new ArrayList<>();
            List<String> parts = new ArrayList<>();
            for (int q : order) {
                if (blame[q]) {
                    conflict.add(new Choice(q, chosen[q]));
                    parts.add(registry.name(q) + " " + version(q));
                }
            }
            conflicts.add(conflict);
            used.add(0);
            String text = String.join(" + ", parts);
            if (learned != null) {
                int row = learned.addRow((text.isEmpty() ? "whatever is chosen" : text) + ": no " + registry.name(p));
                learned.set(row, 0, 0);
            }
        }

        /**
         * Choose versions until nothing more is needed. Return null on success. On failure return the
         * packages whose present choices are to blame: with those choices there is no solution.
         */
        public boolean[] solve() {
            int[] next = nextNeeded();
            int p = next[0];
            if (p < 0) {
                return null;
            }
            boolean[] blame = new boolean[registry.size()];
            if (next[1] >= 0) {
                blame[next[1]] = true;
            }
            for (int i = 0; i < registry.count(p); i++) {
                int q = clash(p, i);
                if (q >= 0) {
                    blame[q] = true;
                    table.mark(p, column(p, i), "target");
                    continue;
                }
                int known = learn ? ruledOut(p, i) : -1;
                if (known >= 0) {
                    for (Choice choice : conflicts.get(known)) {
                        if (choice.pkg() != p) {
                            blame[choice.pkg()] = true;
                        }
                    }
                    table.mark(p, column(p, i), "visited");
                    used.set(known, used.get(known) + 1);
                    if (learned != null) {
                        learned.set(known, 0, used.get(known));
                    }
                    continue;
                }
                chosen[p] = i;
                order.add(p);
                attempts++;
                t.set("versions tried", attempts);
                table.mark(p, column(p, i), "done");
                boolean[] below = solve();
                if (below == null) {
                    return null;
                }
                order.remove(order.size() - 1);
                chosen[p] = -1;
                table.mark(p, column(p, i), "frontier");
                if (learn && !below[p]) {
                    forget(p);
                    return below; // the dead end did not depend on p at all: no other version of p can help
                }
                for (int other = 0; other < blame.length; other++) {
                    if (below[other] && other != p) {
                        blame[other] = true;
                    }
                }
            }
            forget(p);
            if (learn) {
                learnConflict(blame, p);
            }
            return blame;
        }

        /**
         * Going back past package p: what was found out about its versions held only for the choices made
         * before it.
         */
        private void forget(int p) {
            for (int i = 0; i < registry.count(p); i++) {
                table.mark(p, column(p, i), "idle");
            }
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Chosen");
        t.legend("target", "Clashes with a choice already made");
        t.legend("frontier", "Tried: led to a dead end");
        t.legend("visited", "Skipped: a learned conflict rules it out");
        Registry registry = new Registry(input.get("packages"));
        boolean learn = input.get("learn").asBoolean();
        int newest = registry.newest();
        List<String> columns = new ArrayList<>();
        for (int c = 0; c < newest; c++) {
            columns.add("v" + (newest - c));
        }
        TracedGrid table = t.table("versions", registry.names, columns);
        for (int p = 0; p < registry.size(); p++) {
            for (int v : registry.versions.get(p)) {
                table.set(p, newest - v, v);
            }
        }
        TracedGrid learned = learn ? t.table("learned conflicts", List.of(), List.of("times used")) : null;
        Resolver resolver = new Resolver(registry, learn, table, learned, t);
        t.set("versions tried", 0);
        boolean[] failed = resolver.solve();
        if (failed == null) {
            List<String> picked = new ArrayList<>();
            for (int p : resolver.order()) {
                picked.add(registry.name(p) + " " + resolver.version(p));
            }
            t.note("Solved after trying " + resolver.attempts() + " versions: " + String.join(", ", picked));
        } else if (learn) {
            t.note("There is no solution, found after trying " + resolver.attempts()
                    + " versions. The learned conflicts, read from the top, are the explanation: each follows from"
                    + " the ranges and the lines above it");
        } else {
            t.note("There is no solution, found after trying " + resolver.attempts() + " versions");
        }
    }
}
