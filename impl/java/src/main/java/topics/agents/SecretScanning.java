// Secret scanning by entropy: split each line into tokens and look for the ones that could be a key or a
// password. Two rules flag a token: it starts with a prefix that known kinds of key carry, or it is long
// and its characters are spread so evenly (high Shannon entropy per character) that it looks random.
// English words and identifiers repeat a few letters; random keys do not.
package topics.agents;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SecretScanning {
    private SecretScanning() {}

    private static final double LN2 = 0.6931471805599453;
    private static final String SEPARATORS = " \t=:,;\"'()[]{}<>"; // what ends a token
    private static final int LENGTH = 0; // the columns of the table
    private static final int DISTINCT = 1;
    private static final int ENTROPY = 2;
    private static final int PREFIX = 3;
    private static final int FLAGGED = 4;

    /**
     * Shannon entropy in bits per character: the sum over the distinct characters of -p * log2(p), where p
     * is the share of the token's characters that are that one.
     */
    public static double entropy(String token) {
        int[] counts = new int[128];
        for (int i = 0; i < token.length(); i++) {
            counts[token.charAt(i)]++;
        }
        double bits = 0.0;
        for (int code = 0; code < 128; code++) {
            if (counts[code] > 0) {
                double p = (double) counts[code] / token.length();
                bits -= p * (Fmath.log(p) / LN2);
            }
        }
        return bits;
    }

    /** How many different characters the token uses. */
    public static int distinct(String token) {
        boolean[] seen = new boolean[128];
        int count = 0;
        for (int i = 0; i < token.length(); i++) {
            if (!seen[token.charAt(i)]) {
                seen[token.charAt(i)] = true;
                count++;
            }
        }
        return count;
    }

    /** The tokens of a line as {start, end} positions, end exclusive. */
    public static List<int[]> tokens(String line) {
        List<int[]> found = new ArrayList<>();
        int start = -1;
        for (int i = 0; i <= line.length(); i++) {
            if (i < line.length() && SEPARATORS.indexOf(line.charAt(i)) < 0) {
                if (start < 0) {
                    start = i;
                }
            } else if (start >= 0) {
                found.add(new int[] {start, i});
                start = -1;
            }
        }
        return found;
    }

    public static final class Scanner {
        private final List<String> prefixes;
        private final int minLength; // shorter tokens are not looked at
        private final double threshold; // bits per character at which a long token is flagged
        private final Tracer t;
        private final TracedText view;
        private final TracedGrid table;
        private final List<String> flagged = new ArrayList<>();

        public Scanner(String firstLine, List<String> prefixes, int minLength, double threshold, Tracer t) {
            this.prefixes = prefixes;
            this.minLength = minLength;
            this.threshold = threshold;
            this.t = t;
            this.view = t.text("line", firstLine);
            this.table = t.table("candidates", List.of(), List.of("length", "distinct", "entropy", "prefix", "flagged"));
        }

        public int flagged() {
            return flagged.size();
        }

        /** Show the line, step through its tokens, and judge each one long enough to be a secret. */
        public void scanLine(int number, String line) {
            t.set("line number", number);
            if (number > 1) {
                view.splice(0, view.size(), line);
            }
            for (int[] span : tokens(line)) {
                int start = span[0];
                int end = span[1];
                String token = line.substring(start, end);
                view.range("token", start, end - 1);
                if (token.length() < minLength) {
                    continue;
                }
                int row = table.addRow(token.length() <= 10 ? token : token.substring(0, 8) + "..");
                double bits = entropy(token);
                table.set(row, LENGTH, token.length());
                table.set(row, DISTINCT, distinct(token));
                table.setReal(row, ENTROPY, bits);
                String reason = judge(token, bits);
                table.setText(row, PREFIX, reason.equals("prefix") ? "yes" : "no");
                if (reason.equals("pass")) {
                    table.setText(row, FLAGGED, "no");
                    table.mark(row, FLAGGED, "done");
                } else {
                    table.setText(row, FLAGGED, "yes");
                    table.mark(row, FLAGGED, "rejected");
                    for (int i = start; i < end; i++) {
                        view.mark(i, "rejected");
                    }
                    flagged.add(token);
                    t.set("flagged", flagged.size());
                }
            }
            view.range("token", 0, -1);
        }

        /** Why the token is flagged ("prefix" or "entropy"), or "pass". */
        public String judge(String token, double bits) {
            for (String prefix : prefixes) {
                if (token.startsWith(prefix)) {
                    return "prefix";
                }
            }
            if (bits >= threshold) {
                return "entropy";
            }
            return "pass";
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Flagged");
        t.legend("done", "Passed");
        List<String> lines = new ArrayList<>();
        for (Json line : input.get("lines").asList()) {
            lines.add(line.asString());
        }
        List<String> prefixes = new ArrayList<>();
        for (Json prefix : input.get("prefixes").asList()) {
            prefixes.add(prefix.asString());
        }
        Scanner scanner = new Scanner(lines.get(0), prefixes, input.get("min_length").asInt(),
                input.get("threshold").asDouble(), t);
        t.set("flagged", 0);
        for (int number = 0; number < lines.size(); number++) {
            scanner.scanLine(number + 1, lines.get(number));
        }
        int count = scanner.flagged();
        if (count == 0) {
            t.note("Nothing is flagged: the commit goes through");
        } else if (count == 1) {
            t.note("1 token is flagged: the commit is stopped until someone looks at it");
        } else {
            t.note(count + " tokens are flagged: the commit is stopped until someone looks at them");
        }
    }
}
