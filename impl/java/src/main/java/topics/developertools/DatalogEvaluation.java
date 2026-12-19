// Datalog evaluation: derive everything that follows from facts and rules, bottom-up. Naive evaluation
// applies every rule to all facts each round; semi-naive evaluation only joins with the facts that are new.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class DatalogEvaluation {
    private DatalogEvaluation() {}

    /** relation(term, ...). A term is the number of a constant, or -1 - v for variable number v. */
    record Atom(int relation, int[] terms) {}

    /** head :- body. Every variable of the head also appears in the body. */
    record Rule(Atom head, List<Atom> body, int variables) {}

    private static boolean contains(List<int[]> facts, int[] fact) {
        for (int[] known : facts) {
            if (Arrays.equals(known, fact)) {
                return true;
            }
        }
        return false;
    }

    /** relation(term, ...) as text. */
    private static String text(Json source) {
        List<String> terms = new ArrayList<>();
        for (int k = 1; k < source.size(); k++) {
            terms.add(source.get(k).asString());
        }
        return source.get(0).asString() + "(" + String.join(", ", terms) + ")";
    }

    /**
     * Facts and rules about the functions of a call graph.
     *
     * <p>Constants are the nodes of the graph and an edge u -> v is the fact edge_relation(u, v).
     * facts.get(r) lists the tuples of relation r in the order they were added; a relation is derived if
     * it is the head of some rule. Derived relations with two columns are shown as tables, those with
     * one column as marks on the nodes.
     */
    public static final class Engine {
        private final TracedGraph graph;
        private final Tracer t;
        private final int n;
        private final List<String> relations = new ArrayList<>();
        private final List<Integer> arity = new ArrayList<>();
        private final List<List<int[]>> base = new ArrayList<>(); // the facts given, by relation
        private final int edgeRelation;
        private final List<Rule> rules = new ArrayList<>();
        final List<String> ruleText = new ArrayList<>();
        private final List<String> queryNames = new ArrayList<>(); // the variables of the query
        private final Atom query;
        private final TracedGrid[] tables;
        List<List<int[]>> facts = new ArrayList<>();
        final TracedGrid firings;
        private int roundsShown = 0;

        public Engine(TracedGraph graph, Json input, Tracer t) {
            this.graph = graph;
            this.t = t;
            n = graph.size();
            edgeRelation = relation(input.get("edge_relation").asString(), 2);
            for (TracedGraph.Edge edge : graph.edges()) {
                int[] fact = {edge.u(), edge.v()};
                if (!contains(base.get(edgeRelation), fact)) {
                    base.get(edgeRelation).add(fact);
                }
            }
            for (Json fact : input.get("facts").asList()) {
                int r = relation(fact.get(0).asString(), fact.size() - 1);
                int[] constants = new int[fact.size() - 1];
                for (int k = 1; k < fact.size(); k++) {
                    constants[k - 1] = constant(fact.get(k).asString());
                }
                if (!contains(base.get(r), constants)) {  // a relation is a set: a fact given twice counts once
                    base.get(r).add(constants);
                }
            }
            for (Json spec : input.get("rules").asList()) {
                List<String> names = new ArrayList<>();
                List<Atom> body = new ArrayList<>();
                List<String> parts = new ArrayList<>();
                for (Json part : spec.get("body").asList()) {
                    body.add(atom(part, names));
                    parts.add(text(part));
                }
                int bound = names.size();
                Atom head = atom(spec.get("head"), names);
                if (names.size() > bound) {
                    throw new IllegalArgumentException("a variable of the head must appear in the body");
                }
                rules.add(new Rule(head, body, names.size()));
                ruleText.add(text(spec.get("head")) + " :- " + String.join(", ", parts));
            }
            query = atom(input.get("query"), queryNames);
            boolean[] derived = new boolean[relations.size()];
            for (Rule rule : rules) {
                derived[rule.head().relation()] = true;
            }
            List<String> labels = new ArrayList<>();
            for (int u = 0; u < n; u++) {
                labels.add(graph.label(u));
            }
            tables = new TracedGrid[relations.size()];
            for (int r = 0; r < relations.size(); r++) {
                if (derived[r] && arity.get(r) == 2) {
                    tables[r] = t.table(relations.get(r), labels, labels);
                }
                if (!derived[r] && arity.get(r) == 1) {
                    for (int[] fact : base.get(r)) {
                        graph.markNode(fact[0], "target");
                    }
                }
            }
            List<String> methods = new ArrayList<>();
            for (Json method : input.get("methods").asList()) {
                methods.add(method.asString());
            }
            firings = t.table("rule firings", List.of(), methods);
        }

        private int relation(String name, int terms) {
            if (!relations.contains(name)) {
                relations.add(name);
                arity.add(terms);
                base.add(new ArrayList<>());
            }
            int r = relations.indexOf(name);
            if (arity.get(r) != terms) {
                throw new IllegalArgumentException(name + " is used with " + terms + " and with " + arity.get(r) + " terms");
            }
            return r;
        }

        private int constant(String name) {
            for (int u = 0; u < n; u++) {
                if (graph.label(u).equals(name)) {
                    return u;
                }
            }
            throw new IllegalArgumentException(name + " is not a function of the graph");
        }

        /** An atom from ["reaches", "X", "wipe"]: a term that starts with a capital is a variable. */
        private Atom atom(Json source, List<String> names) {
            int[] terms = new int[source.size() - 1];
            for (int k = 1; k < source.size(); k++) {
                String term = source.get(k).asString();
                if (term.charAt(0) >= 'A' && term.charAt(0) <= 'Z') {
                    if (!names.contains(term)) {
                        names.add(term);
                    }
                    terms[k - 1] = -1 - names.indexOf(term);
                } else {
                    terms[k - 1] = constant(term);
                }
            }
            return new Atom(relation(source.get(0).asString(), source.size() - 1), terms);
        }

        /**
         * Every way to satisfy the body of a rule, as the values of its variables. Body atom k may only
         * use the facts of its relation numbered ranges[k][0] up to ranges[k][1].
         */
        private List<int[]> matches(Rule rule, int[][] ranges) {
            int[] unbound = new int[rule.variables()];
            Arrays.fill(unbound, -1);
            List<int[]> partial = new ArrayList<>(List.of(unbound));
            for (int k = 0; k < rule.body().size(); k++) {
                Atom atom = rule.body().get(k);
                List<int[]> extended = new ArrayList<>();
                for (int[] binding : partial) {
                    for (int index = ranges[k][0]; index < ranges[k][1]; index++) {
                        int[] fact = facts.get(atom.relation()).get(index);
                        int[] values = binding.clone();
                        boolean fits = true;
                        for (int position = 0; position < fact.length && fits; position++) {
                            int term = atom.terms()[position];
                            if (term >= 0) {
                                fits = term == fact[position];
                            } else if (values[-1 - term] == -1) {
                                values[-1 - term] = fact[position];
                            } else {
                                fits = values[-1 - term] == fact[position];
                            }
                        }
                        if (fits) {
                            extended.add(values);
                        }
                    }
                }
                partial = extended;
            }
            return partial;
        }

        /** The constants an atom stands for once its variables have values. */
        private static int[] ground(Atom atom, int[] values) {
            int[] fact = new int[atom.terms().length];
            for (int k = 0; k < fact.length; k++) {
                int term = atom.terms()[k];
                fact[k] = term >= 0 ? term : values[-1 - term];
            }
            return fact;
        }

        /**
         * One firing: the body is satisfied, so the head follows. It is new only if it is neither a known
         * fact nor already derived in this round.
         */
        private void fire(Rule rule, int[] values, int round, List<List<int[]>> fresh, boolean again) {
            for (Atom atom : rule.body()) {
                if (atom.relation() == edgeRelation) {
                    int[] edge = ground(atom, values);
                    graph.inspect(edge[0], edge[1]);
                    break;
                }
            }
            int r = rule.head().relation();
            int[] fact = ground(rule.head(), values);
            TracedGrid table = tables[r];
            if (contains(facts.get(r), fact) || contains(fresh.get(r), fact)) {
                if (table != null) {
                    table.get(fact[0], fact[1]); // derived before: this firing was wasted work
                }
                return;
            }
            fresh.get(r).add(fact);
            if (table != null) {
                if (again) {
                    table.mark(fact[0], fact[1], "done");
                } else {
                    table.set(fact[0], fact[1], round);
                }
            } else if (arity.get(r) == 1) {
                graph.markNode(fact[0], "frontier");
            }
        }

        /** Write the number of firings of a round into the table of counts. */
        private void record(int round, int column, int count) {
            if (round > roundsShown) {
                firings.addRow("round " + round);
                roundsShown = round;
            }
            firings.set(round - 1, column, count);
        }

        /**
         * Apply the rules round after round until a round derives nothing new. Returns the number of rule
         * firings.
         *
         * <p>Naive: every body atom ranges over all facts known at the start of the round. Semi-naive: a
         * rule is run once for each body atom, with that atom restricted to the facts derived in the
         * round before, the atoms before it over all facts and the atoms after it over the older facts
         * only, so that no combination of facts is ever joined twice.
         */
        public int evaluate(boolean semiNaive, int column) {
            facts = new ArrayList<>();
            for (List<int[]> given : base) {
                facts.add(new ArrayList<>(given));
            }
            int[] old = new int[relations.size()]; // facts numbered below old[r] were known before the last round
            int total = 0;
            int round = 0;
            while (true) {
                round++;
                t.set("round", round);
                int[] known = new int[relations.size()];
                List<List<int[]>> fresh = new ArrayList<>();
                for (int r = 0; r < relations.size(); r++) {
                    known[r] = facts.get(r).size();
                    fresh.add(new ArrayList<>());
                }
                int count = 0;
                for (Rule rule : rules) {
                    int atoms = rule.body().size();
                    if (!semiNaive) {
                        int[][] ranges = new int[atoms][];
                        for (int k = 0; k < atoms; k++) {
                            ranges[k] = new int[] {0, known[rule.body().get(k).relation()]};
                        }
                        for (int[] values : matches(rule, ranges)) {
                            count++;
                            fire(rule, values, round, fresh, column > 0);
                        }
                        continue;
                    }
                    for (int freshAtom = 0; freshAtom < atoms; freshAtom++) {
                        int[][] ranges = new int[atoms][];
                        for (int k = 0; k < atoms; k++) {
                            int r = rule.body().get(k).relation();
                            if (k < freshAtom) {
                                ranges[k] = new int[] {0, known[r]};
                            } else if (k == freshAtom) {
                                ranges[k] = new int[] {old[r], known[r]};
                            } else {
                                ranges[k] = new int[] {0, old[r]};
                            }
                        }
                        for (int[] values : matches(rule, ranges)) {
                            count++;
                            fire(rule, values, round, fresh, column > 0);
                        }
                    }
                }
                record(round, column, count);
                total += count;
                int added = 0;
                for (int r = 0; r < relations.size(); r++) {
                    old[r] = known[r];
                    facts.get(r).addAll(fresh.get(r));
                    added += fresh.get(r).size();
                }
                if (added == 0) {
                    break;
                }
            }
            t.set("round", null);
            return total;
        }

        /** The facts that fit the query, as the values of its variables. */
        public List<String> answer() {
            List<String> answers = new ArrayList<>();
            for (int[] fact : facts.get(query.relation())) {
                int[] values = new int[queryNames.size()];
                Arrays.fill(values, -1);
                boolean fits = true;
                for (int position = 0; position < fact.length; position++) {
                    int term = query.terms()[position];
                    if (term >= 0) {
                        fits = fits && term == fact[position];
                    } else if (values[-1 - term] == -1) {
                        values[-1 - term] = fact[position];
                    } else {
                        fits = fits && values[-1 - term] == fact[position];
                    }
                }
                if (!fits) {
                    continue;
                }
                if (tables[query.relation()] != null) {
                    tables[query.relation()].mark(fact[0], fact[1], "path");
                }
                if (values.length > 0) {
                    graph.markNode(values[0], "path");
                }
                List<String> names = new ArrayList<>();
                for (int value : values) {
                    names.add(graph.label(value));
                }
                answers.add(String.join(" ", names));
            }
            return answers;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Derived fact about the function");
        t.legend("done", "Derived again by the second method");
        t.legend("path", "Answers the query");
        TracedGraph graph = t.graph("functions", input.get("functions"));
        Engine engine = new Engine(graph, input, t);
        for (Json fact : input.get("facts").asList()) {
            if (fact.size() == 2) {
                t.legend("target", fact.get(0).asString() + " (given)");
                break;
            }
        }
        for (int k = 0; k < engine.ruleText.size(); k++) {
            t.set("rule " + (k + 1), engine.ruleText.get(k));
        }
        List<Json> methods = input.get("methods").asList();
        List<Integer> totals = new ArrayList<>();
        for (int column = 0; column < methods.size(); column++) {
            String method = methods.get(column).asString();
            if (column > 0) {
                t.note("The same facts and rules again, this time " + method
                        + ": a cell is marked when its fact is derived");
            }
            totals.add(engine.evaluate(method.equals("semi-naive"), column));
        }
        int row = engine.firings.addRow("total");
        for (int column = 0; column < totals.size(); column++) {
            engine.firings.set(row, column, totals.get(column));
        }
        List<String> answers = engine.answer();
        String query = text(input.get("query"));
        if (answers.isEmpty()) {
            t.note(query + " holds for nothing");
        } else if (answers.get(0).isEmpty()) {
            t.note(query + " holds");
        } else {
            t.note(query + " holds for " + String.join(", ", answers));
        }
        if (totals.size() == 2) {
            t.note("Both methods derive the same facts in the same rounds: " + methods.get(0).asString()
                    + " fired rules " + totals.get(0) + " times, " + methods.get(1).asString() + " " + totals.get(1)
                    + " times");
        }
    }
}
