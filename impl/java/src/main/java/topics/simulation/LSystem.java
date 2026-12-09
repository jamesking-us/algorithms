// L-systems: rewrite every symbol of a word by its rule, generation after generation, then draw the word with a turtle.
//
// The rules are applied to all symbols at once; a symbol with no rule is copied. The turtle reads
// the final word: F and G draw a step forward, + and - turn left and right by a fixed angle,
// [ saves the turtle's position and heading on a stack and ] returns to the saved state, which
// is how a word draws branches. Other symbols only steer the rewriting.
package topics.simulation;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedStack;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.Deque;
import java.util.HashMap;
import java.util.Map;

public final class LSystem {
    private LSystem() {}

    private static final int LONGEST_SHOWN = 20; // longer words are rewritten without being shown

    /** A grown word, and its text if it is short enough to be shown. */
    public record Grown(String word, TracedText shown) {}

    /** Round to nine decimals, so that 16.000000000000004 is 16 and the dust of cos(90°) does not pile up. */
    private static double snap(double v) {
        return Math.floor(v * 1e9 + 0.5) / 1e9;
    }

    private static String replacement(Map<Character, String> rules, char symbol) {
        return rules.getOrDefault(symbol, String.valueOf(symbol));
    }

    /** One generation: every symbol replaced by its rule, all at once. */
    public static String rewrite(String word, Map<Character, String> rules) {
        StringBuilder after = new StringBuilder();
        for (char symbol : word.toCharArray()) {
            after.append(replacement(rules, symbol));
        }
        return after.toString();
    }

    /** The same, symbol by symbol, on texts that are shown. */
    private static void rewriteShown(TracedText before, TracedText after, Map<Character, String> rules) {
        for (int i = 0; i < before.size(); i++) {
            char symbol = before.get(i);
            after.append(replacement(rules, symbol));
        }
    }

    /** Rewrite the axiom {@code generations} times. Returns the word and, if it is short enough to be shown, its text. */
    public static Grown grow(Tracer t, String axiom, Map<Character, String> rules, int generations) {
        TracedText first = t.text("generation 0", axiom);
        TracedText shown = first;
        String word = axiom;
        for (int generation = 1; generation <= generations; generation++) {
            String after = rewrite(word, rules);
            if (shown != null && after.length() <= LONGEST_SHOWN) {
                TracedText text = t.text("generation " + generation, "");
                text.align(first, 0);
                rewriteShown(shown, text, rules);
                shown = text;
            } else if (shown != null) {
                t.note("Generation " + generation + " has " + after.length()
                        + " symbols: too long to show, so it is rewritten off screen.");
                shown = null;
            }
            word = after;
            t.set("generation", generation);
            t.set("symbols", word.length());
        }
        return new Grown(word, shown);
    }

    /** Walk the turtle along the word, one unit per step. Returns the number of steps drawn. */
    public static int draw(TracedPlane plane, TracedStack saved, String word, TracedText text, double angle, double heading) {
        double turn = angle * Fmath.PI / 180.0;
        double direction = heading * Fmath.PI / 180.0;
        double x = 0.0; // the turtle is at the end of the line being drawn
        double y = 0.0;
        int stroke = 0;
        plane.extend("stroke 0", x, y);
        Deque<double[]> states = new ArrayDeque<>(); // what each point on the saved stack stands for
        int steps = 0;
        for (int i = 0; i < word.length(); i++) {
            char symbol = word.charAt(i);
            if (text != null) {
                text.pointer("turtle", i);
            }
            if (symbol == 'F' || symbol == 'G') {
                x = snap(x + Fmath.cos(direction));
                y = snap(y + Fmath.sin(direction));
                plane.extend("stroke " + stroke, x, y);
                steps++;
            } else if (symbol == '+') {
                direction += turn; // turn left
            } else if (symbol == '-') {
                direction -= turn; // turn right
            } else if (symbol == '[') {
                states.push(new double[] {x, y, direction});
                saved.push(plane.add(x, y)); // a dot marks the saved position
            } else if (symbol == ']') {
                double[] state = states.pop();
                x = state[0];
                y = state[1];
                direction = state[2];
                plane.remove(saved.pop());
                stroke++; // the turtle jumped back: the next steps start a new line
                plane.extend("stroke " + stroke, x, y);
            }
        }
        if (text != null) {
            text.pointer("turtle", -1);
        }
        return steps;
    }

    public static void run(Json input, Tracer t) {
        Map<Character, String> rules = new HashMap<>();
        for (Json rule : input.get("rules").asList()) {
            rules.put(rule.get(0).asString().charAt(0), rule.get(1).asString());
        }
        Grown grown = grow(t, input.get("axiom").asString(), rules, input.get("generations").asInt());
        TracedPlane plane = t.plane("drawing", input.get("plane"));
        TracedStack saved = t.stack("saved");
        int steps = draw(plane, saved, grown.word(), grown.shown(), input.get("angle").asDouble(), input.get("heading").asDouble());
        t.set("steps drawn", steps);
    }
}
