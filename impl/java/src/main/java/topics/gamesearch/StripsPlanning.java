// STRIPS planning in the blocks world. A state is the set of facts that are true, such as
// on(A,B) or clear(C). An action applies when its preconditions are all true, and then deletes
// some facts and adds others. A breadth-first search forward from the start state finds a shortest
// sequence of actions after which every goal fact is true.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class StripsPlanning {
    private StripsPlanning() {}

    private static final int GOAL = 0; // rows of the facts table
    private static final int STATE = 1;
    private static final String TRUE = "✓";

    /** A set of facts as the bits of an integer. */
    static int mask(int... facts) {
        int bits = 0;
        for (int f : facts) {
            bits |= 1 << f;
        }
        return bits;
    }

    record Action(String name, int[] pre, int[] add, int[] delete) {
        int preMask() {
            return mask(pre);
        }

        int addMask() {
            return mask(add);
        }

        int deleteMask() {
            return mask(delete);
        }
    }

    /** The facts and actions of the blocks world for the given blocks, and a hand that holds one block. */
    static final class BlocksWorld {
        final List<String> blocks;
        final List<String> facts = new ArrayList<>();
        final List<Action> actions = new ArrayList<>();

        BlocksWorld(List<String> blocks) {
            this.blocks = blocks;
            for (String x : blocks) {
                for (String y : blocks) {
                    if (!x.equals(y)) {
                        facts.add("on(" + x + "," + y + ")");
                    }
                }
            }
            for (String kind : List.of("ontable", "clear", "holding")) {
                for (String x : blocks) {
                    facts.add(kind + "(" + x + ")");
                }
            }
            facts.add("handempty");
            int hand = fact("handempty");
            for (String x : blocks) {
                actions.add(new Action("pickup(" + x + ")",
                        new int[] {fact("clear(" + x + ")"), fact("ontable(" + x + ")"), hand},
                        new int[] {fact("holding(" + x + ")")},
                        new int[] {fact("ontable(" + x + ")"), fact("clear(" + x + ")"), hand}));
            }
            for (String x : blocks) {
                actions.add(new Action("putdown(" + x + ")", new int[] {fact("holding(" + x + ")")},
                        new int[] {fact("ontable(" + x + ")"), fact("clear(" + x + ")"), hand},
                        new int[] {fact("holding(" + x + ")")}));
            }
            for (String x : blocks) {
                for (String y : blocks) {
                    if (!x.equals(y)) {
                        actions.add(new Action("stack(" + x + "," + y + ")",
                                new int[] {fact("holding(" + x + ")"), fact("clear(" + y + ")")},
                                new int[] {fact("on(" + x + "," + y + ")"), fact("clear(" + x + ")"), hand},
                                new int[] {fact("holding(" + x + ")"), fact("clear(" + y + ")")}));
                    }
                }
            }
            for (String x : blocks) {
                for (String y : blocks) {
                    if (!x.equals(y)) {
                        actions.add(new Action("unstack(" + x + "," + y + ")",
                                new int[] {fact("on(" + x + "," + y + ")"), fact("clear(" + x + ")"), hand},
                                new int[] {fact("holding(" + x + ")"), fact("clear(" + y + ")")},
                                new int[] {fact("on(" + x + "," + y + ")"), fact("clear(" + x + ")"), hand}));
                    }
                }
            }
        }

        int fact(String name) {
            return facts.indexOf(name);
        }

        /** Is the named fact true in {@code state}? */
        boolean holds(int state, String name) {
            return ((state >> fact(name)) & 1) != 0;
        }

        /** The state of towers listed bottom to top, with the hand empty. */
        int fromTowers(Json towers) {
            List<Integer> list = new ArrayList<>();
            list.add(fact("handempty"));
            for (Json tower : towers.asList()) {
                list.add(fact("ontable(" + tower.get(0).asString() + ")"));
                for (int k = 1; k < tower.size(); k++) {
                    list.add(fact("on(" + tower.get(k).asString() + "," + tower.get(k - 1).asString() + ")"));
                }
                list.add(fact("clear(" + tower.get(tower.size() - 1).asString() + ")"));
            }
            return mask(list.stream().mapToInt(Integer::intValue).toArray());
        }

        /** A state as its towers, bottom to top, and the block in the hand in brackets: "AC (B)". */
        String describe(int state) {
            List<String> towers = new ArrayList<>();
            for (String x : blocks) {
                if (!holds(state, "ontable(" + x + ")")) {
                    continue;
                }
                StringBuilder tower = new StringBuilder(x);
                String top = x;
                while (true) {
                    String above = null;
                    for (String y : blocks) {
                        if (!y.equals(top) && holds(state, "on(" + y + "," + top + ")")) {
                            above = y;
                            break;
                        }
                    }
                    if (above == null) {
                        break;
                    }
                    top = above;
                    tower.append(top);
                }
                towers.add(tower.toString());
            }
            for (String x : blocks) {
                if (holds(state, "holding(" + x + ")")) {
                    towers.add("(" + x + ")");
                }
            }
            return String.join(" ", towers);
        }
    }

    record Step(int state, Action action) {}

    static final class Planner {
        private final BlocksWorld world;
        private final Tracer t;
        private final TracedGrid table;
        private final TracedNodes tree;
        private int shown; // the state the table's state row shows

        Planner(BlocksWorld world, Tracer t) {
            this.world = world;
            this.t = t;
            this.table = t.table("facts", List.of("goal", "state"), world.facts);
            this.tree = t.nodes("search", "tree");
        }

        /** Make the state row show {@code state}, changing only the facts that differ. */
        private void show(int state) {
            for (int f = 0; f < world.facts.size(); f++) {
                int now = (state >> f) & 1;
                int before = (shown >> f) & 1;
                if (now == 1 && before == 0) {
                    table.setText(STATE, f, TRUE);
                } else if (before == 1 && now == 0) {
                    table.clear(STATE, f);
                }
            }
            shown = state;
        }

        /** Breadth-first search from {@code start} to a state containing every fact of {@code goal}. */
        List<Action> search(int start, int goal) {
            for (int f = 0; f < world.facts.size(); f++) {
                if (((goal >> f) & 1) == 1) {
                    table.setText(GOAL, f, TRUE);
                }
            }
            TracedNode root = tree.create(0, world.describe(start));
            tree.pointer("start", root);
            Map<Integer, TracedNode> views = new HashMap<>();
            views.put(start, root);
            Map<Integer, Step> cameFrom = new HashMap<>();
            ArrayDeque<Integer> frontier = new ArrayDeque<>();
            frontier.add(start);
            root.mark("frontier");
            int expanded = 0;
            while (!frontier.isEmpty()) {
                int state = frontier.poll();
                TracedNode view = views.get(state);
                view.mark("active");
                show(state);
                expanded++;
                t.set("expanded", expanded);
                if ((state & goal) == goal) {
                    return plan(start, state, cameFrom, views);
                }
                for (Action action : world.actions) {
                    if ((state & action.preMask()) != action.preMask()) {
                        continue; // a precondition is false
                    }
                    int after = (state & ~action.deleteMask()) | action.addMask();
                    if (views.containsKey(after)) {
                        continue; // reached already, by a plan no longer than this one
                    }
                    TracedNode child = tree.create(views.size(), world.describe(after));
                    view.setChild(action.name(), child);
                    child.mark("frontier");
                    views.put(after, child);
                    cameFrom.put(after, new Step(state, action));
                    frontier.add(after);
                }
                view.mark("visited");
            }
            t.note("Every reachable state has been expanded and none satisfies the goal: there is no plan");
            return null;
        }

        /** Follow the search tree back from the goal state, then carry the plan out from the start. */
        private List<Action> plan(int start, int end, Map<Integer, Step> cameFrom, Map<Integer, TracedNode> views) {
            List<Action> actions = new ArrayList<>();
            int state = end;
            while (state != start) {
                views.get(state).mark("path");
                Step step = cameFrom.get(state);
                actions.add(step.action());
                state = step.state();
            }
            views.get(start).mark("path");
            Collections.reverse(actions);
            t.note(world.describe(end) + " satisfies the goal: a plan of " + actions.size() + " actions. Now carry it out");
            show(start);
            state = start;
            for (Action action : actions) {
                t.set("action", action.name());
                for (int f : action.pre()) {
                    table.get(STATE, f); // every precondition holds
                }
                for (int f : action.delete()) {
                    table.clear(STATE, f);
                }
                for (int f : action.add()) {
                    table.setText(STATE, f, TRUE);
                }
                state = (state & ~action.deleteMask()) | action.addMask();
            }
            shown = state;
            t.set("action", null);
            return actions;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "In the queue");
        t.legend("visited", "Expanded");
        t.legend("active", "Expanding");
        t.legend("path", "Plan");
        List<String> blocks = new ArrayList<>();
        for (Json block : input.get("blocks").asList()) {
            blocks.add(block.asString());
        }
        BlocksWorld world = new BlocksWorld(blocks);
        List<Json> names = input.get("goal").asList();
        int[] goalFacts = new int[names.size()];
        for (int k = 0; k < goalFacts.length; k++) {
            goalFacts[k] = world.fact(names.get(k).asString());
        }
        new Planner(world, t).search(world.fromTowers(input.get("start")), mask(goalFacts));
    }
}
