// Hierarchical task network planning in a small travel domain. The planner is given a task, not a
// goal: travel(home, office). A compound task is decomposed by the first of its methods whose
// precondition holds into subtasks, and those in turn, until only primitive actions remain; each action
// is applied to the state when its preconditions hold. If a later task cannot be done, the planner
// backtracks to the latest choice and tries that task's next method. For contrast, a breadth-first
// search over the same primitive actions, with no methods to guide it, looks for any sequence that
// reaches the destination.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedSymbolStack;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class HtnPlanning {
    private HtnPlanning() {}

    private static final int AT = 0, CASH = 1, TICKET = 2; // the columns of the state table
    private static final String[] METHODS = {"by taxi", "on foot", "by train"}; // tried in this order

    /** A task: travel, walk, taxi or train between two places, or buy a ticket at a station (b unused). */
    record Task(String kind, int a, int b) {}

    /** Where the traveller is, their cash, and whether they hold a ticket. */
    record State(int at, int cash, boolean ticket) {}

    /** A task on the agenda with its entry in the decomposition tree. */
    record Pending(Task task, Entry entry) {}

    static final class Domain {
        final List<String> places;
        final List<Integer> stations = new ArrayList<>();
        private final int[][] distance;
        private final int walkLimit;
        private final int taxiBase;
        private final int ticketPrice;

        Domain(List<String> places, List<String> stations, int[][] distance, int walkLimit, int taxiBase, int ticketPrice) {
            this.places = places;
            for (String s : stations) {
                this.stations.add(places.indexOf(s));
            }
            this.distance = distance;
            this.walkLimit = walkLimit;
            this.taxiBase = taxiBase;
            this.ticketPrice = ticketPrice;
        }

        int fare(int a, int b) {
            return taxiBase + distance[a][b];
        }

        int nearestStation(int place) {
            int best = stations.get(0);
            for (int s : stations) {
                if (distance[place][s] < distance[place][best]) {
                    best = s;
                }
            }
            return best;
        }

        /** The state after a primitive action, or null if a precondition is false. */
        State apply(Task action, State state) {
            switch (action.kind()) {
                case "walk":
                    if (state.at() != action.a() || distance[action.a()][action.b()] > walkLimit) {
                        return null;
                    }
                    return new State(action.b(), state.cash(), state.ticket());
                case "taxi":
                    if (state.at() != action.a() || state.cash() < fare(action.a(), action.b())) {
                        return null;
                    }
                    return new State(action.b(), state.cash() - fare(action.a(), action.b()), state.ticket());
                case "buy":
                    if (state.at() != action.a() || state.ticket() || state.cash() < ticketPrice) {
                        return null;
                    }
                    return new State(state.at(), state.cash() - ticketPrice, true);
                default: // train
                    if (state.at() != action.a() || !state.ticket() || !stations.contains(action.a())
                            || !stations.contains(action.b())) {
                        return null;
                    }
                    return new State(action.b(), state.cash(), false);
            }
        }

        String name(Task task) {
            if (task.kind().equals("buy")) {
                return "buy(" + places.get(task.a()) + ")";
            }
            return task.kind() + "(" + places.get(task.a()) + "," + places.get(task.b()) + ")";
        }

        /** The subtasks method m gives travel(x, y), or null if its precondition is false. */
        List<Task> method(int m, Task task, State state) {
            int x = task.a(), y = task.b();
            if (m == 0) { // by taxi, if the fare can be paid
                return state.cash() >= fare(x, y) ? List.of(new Task("taxi", x, y)) : null;
            }
            if (m == 1) { // on foot, if it is close enough
                return distance[x][y] <= walkLimit ? List.of(new Task("walk", x, y)) : null;
            }
            int sx = nearestStation(x), sy = nearestStation(y); // by train, between different stations
            if (sx == sy) {
                return null;
            }
            List<Task> subtasks = new ArrayList<>();
            if (x != sx) {
                subtasks.add(new Task("travel", x, sx));
            }
            subtasks.add(new Task("buy", sx, -1));
            subtasks.add(new Task("train", sx, sy));
            if (sy != y) {
                subtasks.add(new Task("travel", sy, y));
            }
            return subtasks;
        }
    }

    /** A task in the decomposition tree: its node on screen and the entries built below it. */
    static final class Entry {
        final TracedNode node;
        final List<Entry> children = new ArrayList<>();

        Entry(TracedNode node) {
            this.node = node;
        }
    }

    static final class Planner {
        private final Domain domain;
        private final Tracer t;
        final TracedNodes tree;
        private final TracedGrid stateTable;
        private final TracedSymbolStack plan;
        private State shown;
        int decompositions;
        Entry root;

        Planner(Domain domain, Tracer t) {
            this.domain = domain;
            this.t = t;
            tree = t.nodes("decomposition", "tree");
            stateTable = t.table("state", List.of("now"), List.of("at", "cash", "ticket"));
            plan = t.symbolStack("plan");
        }

        /** Make the state table show the state, changing only the cells that differ. */
        private void show(State state) {
            if (shown == null || shown.at() != state.at()) {
                stateTable.setText(0, AT, domain.places.get(state.at()));
            }
            if (shown == null || shown.cash() != state.cash()) {
                stateTable.set(0, CASH, state.cash());
            }
            if (shown == null || shown.ticket() != state.ticket()) {
                stateTable.setText(0, TICKET, state.ticket() ? "yes" : "no");
            }
            shown = state;
        }

        private void count() {
            decompositions++;
            t.set("tasks expanded", decompositions);
        }

        /** Mark an entry and everything below it as abandoned. */
        private void reject(Entry entry) {
            entry.node.mark("rejected");
            for (Entry child : entry.children) {
                reject(child);
            }
        }

        /** Remove what an earlier, abandoned attempt built below a task that is tried again. */
        private void discard(Entry entry) {
            for (Entry child : entry.children) {
                discard(child);
                tree.free(child.node);
            }
            entry.children.clear();
        }

        private Entry add(Entry parent, String field, int value, String label) {
            Entry child = new Entry(tree.create(value, label));
            parent.node.setChild(field, child.node);
            parent.children.add(child);
            return child;
        }

        /** Plan the tasks on the agenda in order, from the state. Return the actions, or null. */
        List<Task> seek(State state, List<Pending> agenda) {
            if (agenda.isEmpty()) {
                return new ArrayList<>();
            }
            Task task = agenda.get(0).task();
            Entry entry = agenda.get(0).entry();
            List<Pending> rest = agenda.subList(1, agenda.size());
            TracedNode node = entry.node;
            show(state);
            count();
            if (!task.kind().equals("travel")) {
                node.mark("active");
                State after = domain.apply(task, state);
                if (after == null) {
                    node.mark("rejected");
                    t.note(domain.name(task) + " cannot be done: a precondition is false");
                    return null;
                }
                plan.push(domain.name(task));
                node.mark("done");
                List<Task> found = seek(after, rest);
                if (found == null) {
                    plan.pop();
                    show(state);
                    return null;
                }
                found.add(0, task);
                return found;
            }
            discard(entry);
            node.mark("active");
            for (int m = 0; m < METHODS.length; m++) {
                List<Task> subtasks = domain.method(m, task, state);
                Entry method = add(entry, "m" + (m + 1), m + 1, METHODS[m]);
                if (subtasks == null) {
                    method.node.mark("rejected");
                    continue;
                }
                method.node.mark("frontier");
                List<Pending> children = new ArrayList<>();
                for (int k = 0; k < subtasks.size(); k++) {
                    children.add(new Pending(subtasks.get(k), add(method, "s" + (k + 1), k + 1, domain.name(subtasks.get(k)))));
                }
                children.addAll(rest);
                List<Task> found = seek(state, children);
                if (found != null) {
                    method.node.mark("done");
                    node.mark("done");
                    return found;
                }
                reject(method);
                show(state);
                t.note(domain.name(task) + " " + METHODS[m] + " leads to a dead end: back up and try the next method");
            }
            node.mark("rejected");
            if (entry != root) {
                t.note("No method of " + domain.name(task) + " works from here: it fails, and so does the choice above it");
            }
            return null;
        }
    }

    /**
     * Breadth-first search over the primitive actions alone. Return the number of states expanded and the
     * length of the shortest plan (-1 if there is none).
     */
    static int[] flatSearch(Domain domain, State start, int goal) {
        int n = domain.places.size();
        List<Task> actions = new ArrayList<>();
        for (int a = 0; a < n; a++) {
            for (int b = 0; b < n; b++) {
                if (a != b) {
                    actions.add(new Task("walk", a, b));
                    actions.add(new Task("taxi", a, b));
                }
            }
        }
        for (int s : domain.stations) {
            actions.add(new Task("buy", s, -1));
            for (int s2 : domain.stations) {
                if (s != s2) {
                    actions.add(new Task("train", s, s2));
                }
            }
        }
        Map<State, Integer> depth = new HashMap<>();
        depth.put(start, 0);
        ArrayDeque<State> frontier = new ArrayDeque<>();
        frontier.add(start);
        int expanded = 0;
        while (!frontier.isEmpty()) {
            State state = frontier.poll();
            expanded++;
            if (state.at() == goal) {
                return new int[] {expanded, depth.get(state)};
            }
            for (Task action : actions) {
                State after = domain.apply(action, state);
                if (after != null && !depth.containsKey(after)) {
                    depth.put(after, depth.get(state) + 1);
                    frontier.add(after);
                }
            }
        }
        return new int[] {expanded, -1};
    }

    /** Plan travel(start, goal) with the methods, then compare with a flat search. */
    static List<Task> htnPlan(Domain domain, int start, int goal, int cash, Tracer t) {
        Planner planner = new Planner(domain, t);
        Task task = new Task("travel", start, goal);
        Entry root = new Entry(planner.tree.create(0, domain.name(task)));
        planner.root = root;
        State state = new State(start, cash, false);
        List<Task> found = planner.seek(state, List.of(new Pending(task, root)));
        if (found == null) {
            t.note("Every method has been tried: there is no way to do " + domain.name(task) + " with " + cash + " in cash");
        } else {
            t.note("A plan of " + found.size() + " actions, found by expanding " + planner.decompositions + " tasks");
        }
        int[] flat = flatSearch(domain, state, goal);
        t.set("flat search expanded", flat[0]);
        if (flat[1] < 0) {
            t.note("A breadth-first search over the primitive actions expands all " + flat[0]
                    + " reachable states and also finds no plan");
        } else {
            t.note("A breadth-first search over the primitive actions, with no methods, expands " + flat[0]
                    + " states to find a plan of " + flat[1] + " actions");
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Expanding");
        t.legend("frontier", "Method chosen");
        t.legend("done", "Done");
        t.legend("rejected", "Failed");
        List<String> places = new ArrayList<>();
        for (Json p : input.get("places").asList()) {
            places.add(p.asString());
        }
        List<String> stations = new ArrayList<>();
        for (Json s : input.get("stations").asList()) {
            stations.add(s.asString());
        }
        List<Json> rows = input.get("distance").asList();
        int[][] distance = new int[rows.size()][];
        for (int k = 0; k < rows.size(); k++) {
            distance[k] = rows.get(k).asIntArray();
        }
        Domain domain = new Domain(places, stations, distance, input.get("walk_limit").asInt(), input.get("taxi_base").asInt(),
                input.get("ticket_price").asInt());
        htnPlan(domain, places.indexOf(input.get("start").asString()), places.indexOf(input.get("goal").asString()),
                input.get("cash").asInt(), t);
    }
}
