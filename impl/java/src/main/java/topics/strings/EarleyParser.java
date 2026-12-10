// Earley parsing: decide whether a context-free grammar derives a string, filling one chart column of dotted rules per position.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedSymbolStack;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class EarleyParser {
    private EarleyParser() {}

    /** Capital letters are nonterminals; every other character is a terminal. */
    public static boolean isNonterminal(char symbol) {
        return symbol >= 'A' && symbol <= 'Z';
    }

    /** A rule: a nonterminal and the non-empty string of symbols it may be replaced by. */
    public record Rule(char head, String body) {}

    /** An item: a rule, how much of its body has been read, and the position where reading it began. */
    private record Item(int rule, int dot, int origin) {}

    /**
     * A grammar given as rules (head, body), where the head is a capital letter and the body a
     * non-empty string of symbols. The head of the first rule is the start symbol.
     *
     * <p>An item is a rule with a dot in its body, saying how much of the body has been read, and an
     * origin, the position where reading the rule began. Column k of the chart holds the items that
     * are possible after reading the first k characters. The table has one row for each dotted rule
     * and one column for each position; a cell lists the origins of the items it holds.
     */
    public static final class Parser {
        private final List<Rule> rules;
        private final TracedText words;
        private final Tracer t;
        private final int n;
        private final List<Integer> firstRow = new ArrayList<>(); // the row of each rule with the dot at the start
        private final List<String> labels = new ArrayList<>();
        private final TracedGrid chart;
        private final TracedSymbolStack agenda;
        private final List<Item> pending = new ArrayList<>(); // the agenda's items
        private final List<List<Item>> columns = new ArrayList<>(); // items in the order added
        private final List<List<List<Integer>>> origins = new ArrayList<>(); // by row, then column

        public Parser(List<Rule> rules, TracedText words, Tracer t) {
            this.rules = rules;
            this.words = words;
            this.t = t;
            this.n = words.size();
            for (Rule rule : rules) {
                firstRow.add(labels.size());
                for (int dot = 0; dot <= rule.body().length(); dot++) {
                    labels.add(rule.head() + "→" + rule.body().substring(0, dot) + "·" + rule.body().substring(dot));
                }
            }
            List<String> positions = new ArrayList<>();
            for (int k = 0; k <= n; k++) positions.add(String.valueOf(k));
            chart = t.table("chart", labels, positions);
            agenda = t.symbolStack("agenda");
            for (int k = 0; k <= n; k++) columns.add(new ArrayList<>());
            for (int r = 0; r < labels.size(); r++) {
                List<List<Integer>> row = new ArrayList<>();
                for (int k = 0; k <= n; k++) row.add(new ArrayList<>());
                origins.add(row);
            }
        }

        private int row(int rule, int dot) {
            return firstRow.get(rule) + dot;
        }

        private String name(int rule, int dot, int origin) {
            return "(" + labels.get(row(rule, dot)) + ", " + origin + ")";
        }

        /** Put an item into a column of the chart, unless it is there already. */
        private void add(int rule, int dot, int origin, int column, int current) {
            int row = row(rule, dot);
            List<Integer> here = origins.get(row).get(column);
            if (here.contains(origin)) return;
            here.add(origin);
            columns.get(column).add(new Item(rule, dot, origin));
            chart.setText(row, column, here.stream().sorted().map(String::valueOf).collect(Collectors.joining(",")));
            if (column == current) {
                agenda.push(name(rule, dot, origin));
                pending.add(new Item(rule, dot, origin));
            }
        }

        public boolean parse() {
            char start = rules.get(0).head();
            for (int r = 0; r < rules.size(); r++) {
                if (rules.get(r).head() == start) add(r, 0, 0, 0, 0);
            }
            for (int k = 0; k <= n; k++) {
                if (k > 0) {
                    words.pointer("k", k);
                    for (Item item : columns.get(k)) { // the items the scans put here wait their turn
                        agenda.push(name(item.rule(), item.dot(), item.origin()));
                        pending.add(item);
                    }
                }
                while (!agenda.isEmpty()) {
                    agenda.pop();
                    Item item = pending.remove(pending.size() - 1);
                    int row = row(item.rule(), item.dot());
                    chart.mark(row, k, "active");
                    String body = rules.get(item.rule()).body();
                    if (item.dot() == body.length()) {
                        complete(item.rule(), item.origin(), k);
                    } else if (isNonterminal(body.charAt(item.dot()))) {
                        predict(body.charAt(item.dot()), k);
                    } else if (k < n) {
                        scan(item.rule(), item.dot(), item.origin(), k);
                    }
                    chart.mark(row, k, "visited");
                }
                if (k < n) {
                    if (columns.get(k + 1).isEmpty()) {
                        words.mark(k, "rejected");
                        t.note("No item in column " + k + " can read '" + words.peek(k) + "': the input is rejected there");
                        return false;
                    }
                    words.mark(k, "done");
                }
            }
            return accept(start);
        }

        /** The dot is before a nonterminal: every rule for it may begin here. */
        private void predict(char symbol, int k) {
            for (int r = 0; r < rules.size(); r++) {
                if (rules.get(r).head() == symbol) add(r, 0, k, k, k);
            }
        }

        /** The dot is before a terminal: if the next character is that terminal, step over it into the next column. */
        private void scan(int rule, int dot, int origin, int k) {
            if (words.get(k) == rules.get(rule).body().charAt(dot)) add(rule, dot + 1, origin, k + 1, k);
        }

        /** A rule was read in full from {@code origin} to k: every item at {@code origin} waiting for its head steps over it. */
        private void complete(int rule, int origin, int k) {
            char head = rules.get(rule).head();
            for (Item item : new ArrayList<>(columns.get(origin))) {
                String body = rules.get(item.rule()).body();
                if (item.dot() < body.length() && body.charAt(item.dot()) == head) {
                    chart.get(row(item.rule(), item.dot()), origin);
                    add(item.rule(), item.dot() + 1, item.origin(), k, k);
                }
            }
        }

        /** Accepted if the last column holds a rule for the start symbol read in full from position 0. */
        private boolean accept(char start) {
            boolean accepted = false;
            for (int r = 0; r < rules.size(); r++) {
                int row = row(r, rules.get(r).body().length());
                if (rules.get(r).head() == start && origins.get(row).get(n).contains(0)) {
                    chart.mark(row, n, "path");
                    accepted = true;
                }
            }
            if (accepted) {
                t.note("Column " + n + " holds a rule for " + start + " read in full from position 0: the input is accepted");
            } else {
                t.note("Column " + n + " holds no rule for " + start + " read in full from position 0: the input is rejected");
            }
            return accepted;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Being processed");
        t.legend("visited", "Processed");
        t.legend("path", "Accepting item");
        List<Rule> rules = new ArrayList<>();
        for (Json rule : input.get("rules").asList()) {
            rules.add(new Rule(rule.get(0).asString().charAt(0), rule.get(1).asString()));
        }
        TracedText words = t.text("input", input.get("input").asString());
        Parser parser = new Parser(rules, words, t);
        boolean accepted = parser.parse();
        t.set("accepted", accepted ? "yes" : "no");
    }
}
