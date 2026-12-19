// LR parsing: build the SLR(1) table of a grammar from its LR(0) item sets, then parse by shifting
// tokens onto a stack and reducing the top of the stack by a rule whenever the table says so.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedStack;
import algoviz.TracedSymbolStack;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.List;

public final class LrParsing {
    private LrParsing() {}

    /** Capital letters are nonterminals; every other character is a terminal. */
    private static boolean isNonterminal(char symbol) {
        return symbol >= 'A' && symbol <= 'Z';
    }

    /** head -> body. A symbol is one character; only the start rule's head, such as E', has two. */
    record Rule(String head, String body) {}

    /** A rule with a mark in its body that says how much of it has been read. */
    record Item(int rule, int dot) {}

    /** From a state, moving the dot over a symbol leads to another state. */
    private record Move(char symbol, int target) {}

    /** Two actions wanted by one cell of the table. */
    record Conflict(int state, char terminal, String first, String second) {}

    /**
     * The SLR(1) parsing table of a grammar.
     *
     * <p>The grammar is given as rules with a non-empty body; the head of the first is the start symbol
     * S. Rule 0, S' -> S, is added in front. A state is a set of items.
     *
     * <p>action[state][terminal] is "s7" (shift and go to state 7), "r3" (reduce by rule 3), "acc" or
     * "" (error); goTo[state][nonterminal] is a state or -1. A cell that would need two different
     * actions is a conflict.
     */
    public static final class Table {
        private final Tracer t;
        final List<Rule> rules = new ArrayList<>();
        String terminals = "";
        String nonterminals = "";
        private final List<List<Item>> states = new ArrayList<>();
        private final List<List<Item>> kernels = new ArrayList<>();
        private final List<List<Move>> moves = new ArrayList<>();
        private final boolean[][] follow;
        final List<String[]> action = new ArrayList<>();
        final List<int[]> goTo = new ArrayList<>();
        final List<Conflict> conflicts = new ArrayList<>();
        TracedGrid grid;

        public Table(List<Rule> grammar, Tracer t) {
            this.t = t;
            String start = grammar.get(0).head();
            rules.add(new Rule(start + "'", start));
            for (Rule rule : grammar) {
                if (rule.head().length() != 1 || !isNonterminal(rule.head().charAt(0))) {
                    throw new IllegalArgumentException("the head of a rule must be one capital letter");
                }
                if (rule.body().isEmpty() || rule.body().indexOf('$') >= 0) {
                    throw new IllegalArgumentException(
                            "the body of a rule must not be empty or contain $, which marks the end of the input");
                }
                if (!nonterminals.contains(rule.head())) {
                    nonterminals += rule.head();
                }
                rules.add(rule);
            }
            for (Rule rule : grammar) {
                for (char symbol : rule.body().toCharArray()) {
                    if (!isNonterminal(symbol) && terminals.indexOf(symbol) < 0) {
                        terminals += symbol;
                    }
                    if (isNonterminal(symbol) && nonterminals.indexOf(symbol) < 0) {
                        throw new IllegalArgumentException(symbol + " has no rule");
                    }
                }
            }
            terminals += '$'; // the end of the input
            buildStates();
            follow = followSets();
        }

        public String ruleText(int rule) {
            return rules.get(rule).head() + " → " + rules.get(rule).body();
        }

        private String itemText(Item item) {
            Rule rule = rules.get(item.rule());
            return rule.head() + "→" + rule.body().substring(0, item.dot()) + "·" + rule.body().substring(item.dot());
        }

        /** The symbol after the dot of an item, or 0 if the dot is at the end. */
        private char nextSymbol(Item item) {
            String body = rules.get(item.rule()).body();
            return item.dot() < body.length() ? body.charAt(item.dot()) : '\0';
        }

        /** A dot before a nonterminal means one of its rules may start here: add each with the dot in front. */
        private List<Item> closure(List<Item> kernel) {
            List<Item> items = new ArrayList<>(kernel);
            for (int k = 0; k < items.size(); k++) {
                char symbol = nextSymbol(items.get(k));
                if (isNonterminal(symbol)) {
                    for (int r = 1; r < rules.size(); r++) {
                        if (rules.get(r).head().charAt(0) == symbol && !items.contains(new Item(r, 0))) {
                            items.add(new Item(r, 0));
                        }
                    }
                }
            }
            return items;
        }

        /** The LR(0) automaton: from each state, moving the dot over a symbol leads to another state. */
        private void buildStates() {
            kernels.add(List.of(new Item(0, 0)));
            states.add(closure(kernels.get(0)));
            for (int k = 0; k < states.size(); k++) {
                List<Item> items = states.get(k);
                StringBuilder symbols = new StringBuilder();
                for (Item item : items) {
                    char symbol = nextSymbol(item);
                    if (symbol != '\0' && symbols.indexOf(String.valueOf(symbol)) < 0) {
                        symbols.append(symbol);
                    }
                }
                List<Move> leaving = new ArrayList<>();
                for (char symbol : symbols.toString().toCharArray()) {
                    List<Item> kernel = new ArrayList<>();
                    for (Item item : items) {
                        if (nextSymbol(item) == symbol) {
                            kernel.add(new Item(item.rule(), item.dot() + 1));
                        }
                    }
                    kernel.sort(Comparator.comparingInt(Item::rule).thenComparingInt(Item::dot));
                    int target = kernels.indexOf(kernel);
                    if (target == -1) {
                        target = kernels.size();
                        kernels.add(kernel);
                        states.add(closure(kernel));
                    }
                    leaving.add(new Move(symbol, target));
                }
                moves.add(leaving);
            }
        }

        /**
         * follow[A][a]: terminal a can come directly after nonterminal A in some sentence.
         *
         * <p>No rule has an empty body, so what a symbol can start with is simple: a terminal starts with
         * itself, a nonterminal with whatever the first symbol of one of its rules starts with.
         */
        private boolean[][] followSets() {
            int count = nonterminals.length();
            int width = terminals.length();
            boolean[][] first = new boolean[count][width];
            boolean changed = true;
            while (changed) {
                changed = false;
                for (int r = 1; r < rules.size(); r++) {
                    int a = nonterminals.indexOf(rules.get(r).head());
                    char start = rules.get(r).body().charAt(0);
                    for (int x = 0; x < width; x++) {
                        boolean starts = isNonterminal(start)
                                ? first[nonterminals.indexOf(start)][x]
                                : start == terminals.charAt(x);
                        if (starts && !first[a][x]) {
                            first[a][x] = true;
                            changed = true;
                        }
                    }
                }
            }
            boolean[][] result = new boolean[count][width];
            result[0][width - 1] = true; // the end of the input can follow the start symbol
            changed = true;
            while (changed) {
                changed = false;
                for (int r = 1; r < rules.size(); r++) {
                    String body = rules.get(r).body();
                    int a = nonterminals.indexOf(rules.get(r).head());
                    for (int k = 0; k < body.length(); k++) {
                        if (!isNonterminal(body.charAt(k))) {
                            continue;
                        }
                        int b = nonterminals.indexOf(body.charAt(k));
                        for (int x = 0; x < width; x++) {
                            boolean after;
                            if (k + 1 == body.length()) {
                                after = result[a][x];
                            } else if (isNonterminal(body.charAt(k + 1))) {
                                after = first[nonterminals.indexOf(body.charAt(k + 1))][x];
                            } else {
                                after = body.charAt(k + 1) == terminals.charAt(x);
                            }
                            if (after && !result[b][x]) {
                                result[b][x] = true;
                                changed = true;
                            }
                        }
                    }
                }
            }
            return result;
        }

        /**
         * Write the table. A move over a terminal is a shift, a move over a nonterminal a goto, and an
         * item with the dot at its end a reduction on every terminal that can follow its head. Returns the
         * number of conflicts.
         */
        public int fill() {
            List<String> rows = new ArrayList<>();
            for (int k = 0; k < states.size(); k++) {
                List<String> items = new ArrayList<>();
                for (Item item : kernels.get(k)) {
                    items.add(itemText(item));
                }
                rows.add(k + ": " + String.join("  ", items));
            }
            List<String> columns = new ArrayList<>();
            for (char symbol : (terminals + nonterminals).toCharArray()) {
                columns.add(String.valueOf(symbol));
            }
            grid = t.table("table", rows, columns);
            int width = terminals.length();
            for (int k = 0; k < states.size(); k++) {
                String[] actions = new String[width];
                Arrays.fill(actions, "");
                action.add(actions);
                int[] targets = new int[nonterminals.length()];
                Arrays.fill(targets, -1);
                goTo.add(targets);
                for (Move move : moves.get(k)) {
                    if (isNonterminal(move.symbol())) {
                        int column = nonterminals.indexOf(move.symbol());
                        targets[column] = move.target();
                        grid.set(k, width + column, move.target());
                    } else {
                        put(k, terminals.indexOf(move.symbol()), "s" + move.target());
                    }
                }
                for (Item item : states.get(k)) {
                    if (nextSymbol(item) != '\0') {
                        continue;
                    }
                    if (item.rule() == 0) {
                        put(k, width - 1, "acc");
                        continue;
                    }
                    int a = nonterminals.indexOf(rules.get(item.rule()).head());
                    for (int x = 0; x < width; x++) {
                        if (follow[a][x]) {
                            put(k, x, "r" + item.rule());
                        }
                    }
                }
            }
            return conflicts.size();
        }

        /** Enter an action. A cell that already holds another one is a conflict; the first stays. */
        private void put(int state, int column, String wanted) {
            String existing = action.get(state)[column];
            if (existing.isEmpty()) {
                action.get(state)[column] = wanted;
                grid.setText(state, column, wanted);
                return;
            }
            conflicts.add(new Conflict(state, terminals.charAt(column), existing, wanted));
            grid.setText(state, column, existing.charAt(0) + "/" + wanted.charAt(0));
            grid.mark(state, column, "target");
            String both;
            if (existing.equals("acc")) {
                both = "accept";
            } else if (existing.charAt(0) == 's') {
                both = "shift";
            } else {
                both = "reduce by " + ruleText(Integer.parseInt(existing.substring(1)));
            }
            t.note("Conflict in state " + state + " on " + terminals.charAt(column) + ": " + both + ", or reduce by "
                    + ruleText(Integer.parseInt(wanted.substring(1))) + "? One lookahead token cannot decide");
        }
    }

    /** A node of the parse tree: a symbol and, for a nonterminal, the nodes of the rule's body. */
    record Tree(String symbol, List<Tree> kids, TracedNode view) {}

    /** A shift-reduce parser driven by a table without conflicts. */
    public static final class Parser {
        private final Table table;
        private final TracedText words; // the input with the end marker $ after it
        private final Tracer t;
        int errorAt = -1;
        Tree root = null;

        public Parser(Table table, TracedText words, Tracer t) {
            this.table = table;
            this.words = words;
            this.t = t;
        }

        /**
         * The state on top of the stack and the next token select an action, until the table says accept
         * or has no entry. Returns whether the input is a sentence of the grammar.
         */
        public boolean parse() {
            TracedStack states = t.stack("states");
            TracedSymbolStack symbols = t.symbolStack("symbols");
            TracedNodes nodes = t.nodes("parse tree", "tree");
            List<Tree> forest = new ArrayList<>(); // the tree of each symbol on the stack
            int width = table.terminals.length();
            states.push(0);
            int position = 0;
            while (true) {
                words.pointer("next", position);
                char token = words.peek(position);
                int state = states.top();
                int column = table.terminals.indexOf(token);
                String action = "";
                if (column != -1) {
                    table.grid.get(state, column);
                    action = table.action.get(state)[column];
                }
                if (action.equals("acc")) {
                    root = forest.get(forest.size() - 1);
                    root.view().mark("done");
                    t.note("The whole input has been reduced to the start symbol: accepted");
                    return true;
                }
                if (action.isEmpty()) {
                    errorAt = position;
                    words.mark(position, "target");
                    List<String> expected = new ArrayList<>();
                    for (int x = 0; x < width; x++) {
                        if (!table.action.get(state)[x].isEmpty()) {
                            expected.add(String.valueOf(table.terminals.charAt(x)));
                        }
                    }
                    String found = position == words.size() - 1 ? "the end of the input" : "'" + token + "'";
                    t.note("Syntax error at position " + (position + 1) + ": found " + found + ", expected "
                            + String.join(" or ", expected));
                    return false;
                }
                if (action.charAt(0) == 's') {
                    String symbol = String.valueOf(token);
                    symbols.push(symbol);
                    states.push(Integer.parseInt(action.substring(1)));
                    forest.add(new Tree(symbol, List.of(), nodes.create(0, symbol)));
                    words.mark(position, "done");
                    position++;
                    continue;
                }
                int rule = Integer.parseInt(action.substring(1));
                String head = table.rules.get(rule).head();
                int length = table.rules.get(rule).body().length();
                t.set("reduce", table.ruleText(rule));
                List<Tree> kids = new ArrayList<>(forest.subList(forest.size() - length, forest.size()));
                for (int k = 0; k < length; k++) {
                    symbols.pop();
                    states.pop();
                    forest.remove(forest.size() - 1);
                }
                Tree parent = new Tree(head, kids, nodes.create(0, head));
                for (int k = 0; k < length; k++) {
                    parent.view().setChild(Integer.toString(k), kids.get(k).view());
                }
                int exposed = states.top();
                int gotoColumn = table.nonterminals.indexOf(head);
                table.grid.get(exposed, width + gotoColumn);
                symbols.push(head);
                states.push(table.goTo.get(exposed)[gotoColumn]);
                forest.add(parent);
            }
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Conflict or syntax error");
        t.legend("done", "Read");
        List<Rule> rules = new ArrayList<>();
        for (Json rule : input.get("rules").asList()) {
            rules.add(new Rule(rule.get(0).asString(), rule.get(1).asString()));
        }
        if (rules.isEmpty()) {
            throw new IllegalArgumentException("a grammar needs at least one rule");
        }
        String sentence = input.get("input").asString();
        if (sentence.indexOf('$') >= 0) {
            throw new IllegalArgumentException("$ marks the end of the input and cannot be part of it");
        }
        TracedText words = t.text("input", sentence + "$");
        Table table = new Table(rules, t);
        for (int rule = 1; rule < table.rules.size(); rule++) {
            t.set("rule " + rule, table.ruleText(rule));
        }
        int conflicts = table.fill();
        if (conflicts > 0) {
            t.note(conflicts + " conflict" + (conflicts == 1 ? "" : "s")
                    + ": a cell of the table would need two actions, so the grammar is not SLR(1) and no parser "
                    + "can be built from it");
            t.set("accepted", "no parser");
            return;
        }
        Parser parser = new Parser(table, words, t);
        boolean accepted = parser.parse();
        t.set("accepted", accepted ? "yes" : "no");
    }
}
