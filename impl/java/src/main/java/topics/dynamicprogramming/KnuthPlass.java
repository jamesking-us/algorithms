// Knuth-Plass line breaking: split a paragraph into lines of a given width so that the lines are as even as
// possible, instead of filling each line as full as it will go.
//
// A line of words i..j-1 is as long as their letters plus one space between each pair. Its badness is the
// square of the room left over, except on the last line, which may end short for free. First fit puts each
// word on the current line if it fits and starts a new line if not. Least badness tries every place to
// break: best[j], the least total badness of a paragraph that ends a line after word j, is the smallest
// best[i] + badness(i, j) over every line i..j-1 that fits.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class KnuthPlass {
    private KnuthPlass() {}

    // Alternate lines of a layout in these colours.
    private static final String[] LINE_STATES = {"frontier", "tree"};

    /** The width of a line holding words i..j-1, with one space between neighbours. */
    public static int lineWidth(int[] lengths, int i, int j) {
        int width = j - i - 1;
        for (int k = i; k < j; k++) {
            width += lengths[k];
        }
        return width;
    }

    /** The square of the space left on a line; the last line may end short for free. */
    public static int badness(int width, int room, boolean last) {
        return last ? 0 : (room - width) * (room - width);
    }

    /** Fill each line as far as it will go. Returns the index after the last word of every line. */
    public static List<Integer> firstFit(TracedArray words, int room) {
        List<Integer> breaks = new ArrayList<>();
        int start = 0;
        int width = 0;
        for (int k = 0; k < words.size(); k++) {
            int length = words.get(k);
            if (k > start && width + 1 + length > room) {
                breaks.add(k); // word k does not fit: the line ends before it
                start = k;
                width = length;
            } else {
                width = k == start ? length : width + 1 + length;
            }
            words.range("line", start, k);
        }
        breaks.add(words.size());
        words.range("line", 1, 0);
        return breaks;
    }

    /** Fill best[j] for every j by trying each line that can end after word j. Returns the chosen line ends. */
    public static List<Integer> leastBadness(TracedArray words, TracedGrid best, String[] names, int[] lengths,
            int room) {
        int n = lengths.length;
        int[] starts = new int[n + 1]; // where the last line of the best paragraph up to j begins
        best.set(0, 0, 0);
        for (int j = 1; j <= n; j++) {
            words.pointer("line ends", j - 1);
            int choice = -1;
            int lowest = 0;
            for (int i = j - 1; i >= 0; i--) { // longer and longer last lines, until one no longer fits
                int width = lineWidth(lengths, i, j);
                if (width > room) {
                    break;
                }
                words.range("line", i, j - 1);
                int cost = best.get(0, i) + badness(width, room, j == n);
                if (choice < 0 || cost < lowest) {
                    choice = i;
                    lowest = cost;
                }
            }
            best.set(0, j, lowest);
            starts[j] = choice;
            best.setText(1, j, names[choice]);
        }
        words.range("line", 1, 0);
        words.pointer("line ends", -1);
        List<Integer> breaks = new ArrayList<>();
        int end = n;
        while (end > 0) { // follow the choices back from the end
            best.mark(0, end, "path");
            breaks.add(end);
            end = starts[end];
        }
        best.mark(0, 0, "path");
        Collections.reverse(breaks);
        return breaks;
    }

    public static int totalBadness(int[] lengths, List<Integer> breaks, int room) {
        int total = 0;
        int start = 0;
        for (int end : breaks) {
            total += badness(lineWidth(lengths, start, end), room, end == lengths.length);
            start = end;
        }
        return total;
    }

    private static List<double[]> box(double x0, double x1, double y) {
        return List.of(new double[] {x0, y - 0.3}, new double[] {x1, y - 0.3}, new double[] {x1, y + 0.3},
                new double[] {x0, y + 0.3});
    }

    /** Set the paragraph on the page: a box for each word, and the room left over on each line shaded. */
    private static void draw(TracedPlane page, String[] names, int[] lengths, List<Integer> breaks, int room) {
        int start = 0;
        for (int line = 0; line < breaks.size(); line++) {
            int end = breaks.get(line);
            double y = -line;
            double x = 0;
            for (int k = start; k < end; k++) {
                double length = lengths[k];
                page.path("word " + (k + 1), box(x, x + length, y), true, LINE_STATES[line % 2], true);
                page.add(x + length / 2.0, y, names[k], "dot");
                x += length + 1;
            }
            x -= 1;
            if (end < lengths.length && x < room) {
                page.path("room " + (line + 1), box(x, room, y), true, "rejected", true);
            }
            start = end;
        }
    }

    private static TracedPlane page(Tracer t, String id, int room, int lines) {
        TracedPlane plane = t.plane(id, Json.parse("{\"x_min\":-1,\"x_max\":" + (room + 1) + ",\"y_min\":" + (-lines)
                + ",\"y_max\":1}"));
        plane.path("margin", List.of(new double[] {room, 0.6}, new double[] {room, 0.4 - lines}), false, "target");
        return plane;
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Room left over");
        t.legend("target", "Right margin");
        String[] names = input.get("text").asString().split(" ", -1);
        int room = input.get("width").asInt();
        int[] lengths = new int[names.length];
        for (int k = 0; k < names.length; k++) {
            lengths[k] = names[k].length();
        }
        TracedArray words = t.labelledArray("words", lengths, Arrays.asList(names));
        t.set("width", room);

        t.note("First fit: put each word on the current line if it fits there");
        List<Integer> greedy = firstFit(words, room);
        t.set("first fit badness", totalBadness(lengths, greedy, room));
        draw(page(t, "first fit", room, greedy.size()), names, lengths, greedy, room);

        t.note("Least badness: best[j] is the least total badness of the paragraph up to a line ending after word j");
        List<String> columns = new ArrayList<>();
        columns.add("start");
        columns.addAll(Arrays.asList(names));
        TracedGrid best = t.table("best", List.of("badness", "line starts"), columns);
        List<Integer> chosen = leastBadness(words, best, names, lengths, room);
        t.set("least badness", totalBadness(lengths, chosen, room));
        draw(page(t, "least badness", room, chosen.size()), names, lengths, chosen, room);
    }
}
