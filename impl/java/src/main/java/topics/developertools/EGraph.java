// E-graphs and equality saturation: keep every form of an expression that the rewrite rules can reach
// in one shared structure, instead of committing to one rewrite at a time, and then pick the cheapest.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class EGraph {
    private EGraph() {}

    /** The cost of a class no term has been found for yet. */
    private static final int UNKNOWN = 1_000_000;

    /**
     * An expression or a pattern: an operator with arguments, or a leaf. A leaf whose name starts with
     * `?` is a pattern variable, which matches anything.
     */
    record Term(String op, List<Term> kids) {
        boolean isVariable() {
            return op.startsWith("?");
        }
    }

    /** Reads terms from a list of tokens, one after the other. */
    private static final class Reader {
        private final List<String> tokens;
        private int at = 0;

        Reader(List<String> tokens) {
            this.tokens = tokens;
        }

        boolean done() {
            return at == tokens.size();
        }

        /** The term that starts at the current token; the reader moves to the token after it. */
        Term read() {
            if (done() || tokens.get(at).equals(")")) {
                throw new IllegalArgumentException("a term is missing");
            }
            if (!tokens.get(at).equals("(")) {
                at++;
                return new Term(tokens.get(at - 1), new ArrayList<>());
            }
            if (at + 1 >= tokens.size() || tokens.get(at + 1).equals("(") || tokens.get(at + 1).equals(")")) {
                throw new IllegalArgumentException("an operator is missing");
            }
            Term term = new Term(tokens.get(at + 1), new ArrayList<>());
            at += 2;
            while (!done() && !tokens.get(at).equals(")")) {
                term.kids().add(read());
            }
            if (done()) {
                throw new IllegalArgumentException("a closing bracket is missing");
            }
            at++;
            return term;
        }
    }

    /** `(* a 2)` is a * 2: an operator and then its arguments, in brackets. A bare word is a leaf. */
    static Term parse(String source) {
        List<String> tokens = new ArrayList<>();
        for (String token : source.replace("(", " ( ").replace(")", " ) ").split(" ")) {
            if (!token.isEmpty()) {
                tokens.add(token);
            }
        }
        Reader reader = new Reader(tokens);
        Term term = reader.read();
        if (!reader.done()) {
            throw new IllegalArgumentException("there is text after the end of the term");
        }
        return term;
    }

    static String show(Term term) {
        if (term.kids().isEmpty()) {
            return term.op();
        }
        List<String> parts = new ArrayList<>();
        for (Term kid : term.kids()) {
            parts.add(kid.kids().isEmpty() ? show(kid) : "(" + show(kid) + ")");
        }
        return String.join(" " + term.op() + " ", parts);
    }

    private static boolean same(Term a, Term b) {
        if (!a.op().equals(b.op()) || a.kids().size() != b.kids().size()) {
            return false;
        }
        for (int k = 0; k < a.kids().size(); k++) {
            if (!same(a.kids().get(k), b.kids().get(k))) {
                return false;
            }
        }
        return true;
    }

    record Rule(String name, Term lhs, Term rhs) {}

    /** What one operator costs; anything the table does not list, such as a leaf, costs 1. */
    private static int costOf(String op, Json costs) {
        return costs.has(op) ? costs.get(op).asInt() : 1;
    }

    static int termCost(Term term, Json costs) {
        int cost = costOf(term.op(), costs);
        for (Term kid : term.kids()) {
            cost += termCost(kid, costs);
        }
        return cost;
    }

    /** The number of operators and leaves in a term. */
    private static int termSize(Term term) {
        int size = 1;
        for (Term kid : term.kids()) {
            size += termSize(kid);
        }
        return size;
    }

    // -- rewriting one term at a time ------------------------------------------------------

    /** Whether the pattern fits the term, binding the pattern's variables in `bound`. */
    private static boolean matchTerm(Term pattern, Term term, Map<String, Term> bound) {
        if (pattern.isVariable()) {
            if (bound.containsKey(pattern.op())) {
                return same(bound.get(pattern.op()), term);
            }
            bound.put(pattern.op(), term);
            return true;
        }
        if (!pattern.op().equals(term.op()) || pattern.kids().size() != term.kids().size()) {
            return false;
        }
        for (int k = 0; k < pattern.kids().size(); k++) {
            if (!matchTerm(pattern.kids().get(k), term.kids().get(k), bound)) {
                return false;
            }
        }
        return true;
    }

    private static Term substitute(Term pattern, Map<String, Term> bound) {
        if (pattern.isVariable()) {
            return bound.get(pattern.op());
        }
        List<Term> kids = new ArrayList<>();
        for (Term kid : pattern.kids()) {
            kids.add(substitute(kid, bound));
        }
        return new Term(pattern.op(), kids);
    }

    /** Apply the rule at the first place it fits, looking at a term before its arguments. */
    private static Term rewriteFirst(Term term, Rule rule) {
        Map<String, Term> bound = new HashMap<>();
        if (matchTerm(rule.lhs(), term, bound)) {
            return substitute(rule.rhs(), bound);
        }
        for (int k = 0; k < term.kids().size(); k++) {
            Term changed = rewriteFirst(term.kids().get(k), rule);
            if (changed != null) {
                List<Term> kids = new ArrayList<>(term.kids());
                kids.set(k, changed);
                return new Term(term.op(), kids);
            }
        }
        return null;
    }

    /**
     * Rewrite destructively: at each step apply the first rule in the list that fits anywhere, and
     * forget the term it replaced. Stops when no rule fits or after maxSteps steps.
     */
    static Term greedy(Term term, List<Rule> rules, int maxSteps, Tracer t) {
        TracedText strip = t.text("rewriting", show(term).replace(" ", ""));
        for (int step = 1; step <= maxSteps; step++) {
            Term changed = null;
            for (Rule rule : rules) {
                changed = rewriteFirst(term, rule);
                if (changed != null) {
                    t.set("greedy step", step + ": " + rule.name());
                    break;
                }
            }
            if (changed == null) {
                t.note("No rule fits " + show(term) + ": rewriting one step at a time ends here");
                return term;
            }
            strip.splice(0, strip.size(), show(changed).replace(" ", ""));
            term = changed;
        }
        t.note("Stopped after " + maxSteps + " steps with a rule still fitting");
        return term;
    }

    // -- the e-graph -----------------------------------------------------------------------

    /** A place where a rule fits: the rule, the class it matched, and what its variables stand for. */
    private record Match(int rule, int cls, Map<String, Integer> bindings) {}

    /**
     * E-nodes grouped into e-classes of equal terms.
     *
     * <p>E-node i has an operator and argument classes. `parent` is a union-find forest over the node
     * numbers: a class is named by the smallest node in it, and find(i) gives the class of node i.
     * `memo` maps an operator with its argument classes to the node that already stands for it, so the
     * same term is never stored twice (hash-consing).
     */
    public static final class Graph {
        private final Tracer t;
        private final Json costs;
        private final int maxNodes;
        private final List<String> op = new ArrayList<>();
        private final List<List<Integer>> args = new ArrayList<>();
        private final List<Integer> parent = new ArrayList<>();
        private final List<Boolean> alive = new ArrayList<>(); // false for a node that has become a copy of an earlier one
        private final List<Integer> shown = new ArrayList<>(); // the class each row of the table shows
        private Map<String, Integer> memo = new HashMap<>();
        private boolean full = false;
        private final TracedGrid table;

        public Graph(Json costs, int maxNodes, Tracer t) {
            this.t = t;
            this.costs = costs;
            this.maxNodes = maxNodes;
            table = t.table("e-nodes", List.of(), List.of("class", "cost"));
        }

        public int size() {
            return op.size();
        }

        public int find(int a) {
            while (parent.get(a) != a) {
                parent.set(a, parent.get(parent.get(a)));
                a = parent.get(a);
            }
            return a;
        }

        private String key(String operator, List<Integer> arguments) {
            List<String> classes = new ArrayList<>();
            for (int a : arguments) {
                classes.add(Integer.toString(find(a)));
            }
            return operator + "(" + String.join(",", classes) + ")";
        }

        /**
         * The class of the term `operator(arguments)`, adding a node for it unless one exists. Returns
         * -1 when the graph is full.
         */
        public int add(String operator, List<Integer> arguments) {
            String key = key(operator, arguments);
            if (memo.containsKey(key)) {
                return find(memo.get(key));
            }
            if (size() == maxNodes) {
                full = true;
                return -1;
            }
            int node = size();
            List<Integer> classes = new ArrayList<>();
            List<String> names = new ArrayList<>();
            for (int a : arguments) {
                classes.add(find(a));
                names.add("e" + find(a));
            }
            op.add(operator);
            args.add(classes);
            parent.add(node);
            alive.add(true);
            shown.add(node);
            memo.put(key, node);
            String label = names.isEmpty() ? operator : String.join(" " + operator + " ", names);
            table.addRow("e" + node + ": " + label);
            table.set(node, 0, node);
            return node;
        }

        public int addTerm(Term term) {
            List<Integer> arguments = new ArrayList<>();
            for (Term kid : term.kids()) {
                arguments.add(addTerm(kid));
            }
            return add(term.op(), arguments);
        }

        /** Declare two classes equal. Returns false if they already were. */
        public boolean union(int a, int b) {
            a = find(a);
            b = find(b);
            if (a == b) {
                return false;
            }
            parent.set(Math.max(a, b), Math.min(a, b));
            for (int node = 0; node < size(); node++) {
                int cls = find(node);
                if (shown.get(node) != cls) {
                    shown.set(node, cls);
                    table.set(node, 0, cls);
                }
            }
            return true;
        }

        /**
         * Restore the invariant after unions: two nodes with the same operator and equal argument classes
         * are the same term, so their classes are merged and the later node is retired.
         */
        public void rebuild() {
            boolean changed = true;
            while (changed) {
                changed = false;
                Map<String, Integer> fresh = new HashMap<>();
                for (int node = 0; node < size(); node++) {
                    if (!alive.get(node)) {
                        continue;
                    }
                    String key = key(op.get(node), args.get(node));
                    if (!fresh.containsKey(key)) {
                        fresh.put(key, node);
                        continue;
                    }
                    alive.set(node, false);
                    table.mark(node, 0, "rejected");
                    if (union(fresh.get(key), node)) {
                        changed = true;
                    }
                }
                memo = fresh;
            }
        }

        /** Every way the pattern fits some term of the class, as bindings of its variables to classes. */
        public List<Map<String, Integer>> match(Term pattern, int cls, Map<String, Integer> bound) {
            cls = find(cls);
            List<Map<String, Integer>> found = new ArrayList<>();
            if (pattern.isVariable()) {
                if (bound.containsKey(pattern.op())) {
                    if (find(bound.get(pattern.op())) == cls) {
                        found.add(bound);
                    }
                    return found;
                }
                Map<String, Integer> extended = new HashMap<>(bound);
                extended.put(pattern.op(), cls);
                found.add(extended);
                return found;
            }
            for (int node = 0; node < size(); node++) {
                if (!alive.get(node) || find(node) != cls) {
                    continue;
                }
                if (!op.get(node).equals(pattern.op()) || args.get(node).size() != pattern.kids().size()) {
                    continue;
                }
                List<Map<String, Integer>> partial = new ArrayList<>(List.of(bound));
                for (int k = 0; k < pattern.kids().size(); k++) {
                    List<Map<String, Integer>> extended = new ArrayList<>();
                    for (Map<String, Integer> bindings : partial) {
                        extended.addAll(match(pattern.kids().get(k), args.get(node).get(k), bindings));
                    }
                    partial = extended;
                }
                found.addAll(partial);
            }
            return found;
        }

        /** Add the pattern with its variables filled in. Returns its class, or -1 if the graph is full. */
        public int instantiate(Term pattern, Map<String, Integer> bound) {
            if (pattern.isVariable()) {
                return bound.get(pattern.op());
            }
            List<Integer> arguments = new ArrayList<>();
            for (Term kid : pattern.kids()) {
                int argument = instantiate(kid, bound);
                if (argument == -1) {
                    return -1;
                }
                arguments.add(argument);
            }
            return add(pattern.op(), arguments);
        }

        /**
         * Apply every rule everywhere it fits, adding the result beside what it matched instead of in its
         * place, until a round adds nothing. Returns false if a limit stopped it first.
         */
        public boolean saturate(List<Rule> rules, TracedGrid ruleTable, int maxIterations) {
            int[] merges = new int[rules.size()];
            int[] counted = new int[rules.size()];
            Arrays.fill(counted, -1);
            for (int iteration = 1; iteration <= maxIterations; iteration++) {
                t.set("iteration", iteration);
                List<Match> matches = new ArrayList<>();
                for (int r = 0; r < rules.size(); r++) {
                    int count = 0;
                    for (int cls = 0; cls < size(); cls++) {
                        if (find(cls) == cls) {
                            for (Map<String, Integer> bindings : match(rules.get(r).lhs(), cls, new HashMap<>())) {
                                matches.add(new Match(r, cls, bindings));
                                count++;
                            }
                        }
                    }
                    if (count != counted[r]) {
                        counted[r] = count;
                        ruleTable.set(r, 0, count);
                    }
                }
                int before = size();
                boolean merged = false;
                for (Match found : matches) { // all matches were found before anything is changed
                    int result = instantiate(rules.get(found.rule()).rhs(), found.bindings());
                    if (result == -1) {
                        break;
                    }
                    if (union(found.cls(), result)) {
                        merged = true;
                        merges[found.rule()]++;
                        ruleTable.set(found.rule(), 1, merges[found.rule()]);
                    }
                }
                rebuild();
                t.set("e-nodes", size());
                if (full) {
                    return false;
                }
                if (size() == before && !merged) {
                    return true;
                }
            }
            return false;
        }

        /**
         * The cheapest term of a class. The cost of a node is its operator's cost plus the cost of the
         * cheapest term of each argument class; repeat until no class gets cheaper.
         */
        public Term extract(int root) {
            int[] best = new int[size()]; // by class: the cost of its cheapest term, and the node at its top
            int[] choice = new int[size()];
            int[] nodeCost = new int[size()];
            Arrays.fill(best, UNKNOWN);
            Arrays.fill(choice, -1);
            Arrays.fill(nodeCost, UNKNOWN);
            boolean changed = true;
            while (changed) {
                changed = false;
                for (int node = 0; node < size(); node++) {
                    if (!alive.get(node)) {
                        continue;
                    }
                    int cost = costOf(op.get(node), costs);
                    for (int argument : args.get(node)) {
                        cost = Math.min(UNKNOWN, cost + best[find(argument)]);
                    }
                    nodeCost[node] = cost;
                    int cls = find(node);
                    if (cost < best[cls]) {
                        best[cls] = cost;
                        choice[cls] = node;
                        changed = true;
                    }
                }
            }
            for (int node = 0; node < size(); node++) {
                if (alive.get(node) && nodeCost[node] < UNKNOWN) {
                    table.set(node, 1, nodeCost[node]);
                }
            }
            return build(find(root), choice);
        }

        private Term build(int cls, int[] choice) {
            int node = choice[cls];
            table.mark(node, 1, "path");
            List<Term> kids = new ArrayList<>();
            for (int argument : args.get(node)) {
                kids.add(build(find(argument), choice));
            }
            return new Term(op.get(node), kids);
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Copy of an earlier node");
        t.legend("path", "In the cheapest term");
        Term expression = parse(input.get("expression").asString());
        List<Rule> rules = new ArrayList<>();
        List<String> ruleLabels = new ArrayList<>();
        for (Json rule : input.get("rules").asList()) {
            Rule parsed = new Rule(rule.get("name").asString(), parse(rule.get("lhs").asString()),
                    parse(rule.get("rhs").asString()));
            rules.add(parsed);
            ruleLabels.add(parsed.name() + ": " + show(parsed.lhs()) + " => " + show(parsed.rhs()));
        }
        Json costs = input.get("costs");
        int maxNodes = input.get("max_nodes").asInt();
        if (termSize(expression) > maxNodes) {
            throw new IllegalArgumentException("max_nodes is too small to hold the expression");
        }
        TracedGrid ruleTable = t.table("rules", ruleLabels, List.of("matches", "merges"));
        t.set("start cost", termCost(expression, costs));
        Term stuck = greedy(expression, rules, input.get("max_greedy_steps").asInt(), t);
        t.set("greedy cost", termCost(stuck, costs));

        Graph graph = new Graph(costs, maxNodes, t);
        int root = graph.addTerm(expression);
        boolean saturated = graph.saturate(rules, ruleTable, input.get("max_iterations").asInt());
        if (saturated) {
            t.note("A whole round added nothing: the e-graph is saturated with " + graph.size()
                    + " e-nodes, and holds every form the rules can reach");
        } else {
            t.note("Stopped at the limit with " + graph.size() + " e-nodes and rules still adding more: the "
                    + "answer is the best form found so far, not the best there is");
        }
        Term best = graph.extract(root);
        t.set("best", show(best));
        t.set("best cost", termCost(best, costs));
    }
}
