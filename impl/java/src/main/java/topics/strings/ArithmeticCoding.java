// Arithmetic coding: narrow an interval once per symbol, in proportion to its probability; the bits name a point inside it.
//
// This is the integer coder of Witten, Neal and Cleary with 8-bit code values. Whenever the
// interval lies in one half of the code values, the leading bit of every number in it is
// known: that bit is sent and the interval is doubled, so it never gets too narrow to split.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ArithmeticCoding {
    private ArithmeticCoding() {}

    public static final int BITS = 8;
    public static final int WHOLE = 1 << BITS; // code values run from 0 to 255
    public static final int HALF = WHOLE / 2;
    public static final int QUARTER = WHOLE / 4;
    private static final int FROM = 0, TO = 1; // the rows of the model: each symbol owns the counts from..to-1 of the total
    private static final double LINE = 3.0, SPLIT = 2.0, LABELS = 1.3; // heights in the picture of the number line

    /** A table of where each symbol's share of the counts starts and ends. */
    public static TracedGrid buildModel(String symbols, int[] counts, Tracer t) {
        List<String> labels = new ArrayList<>();
        for (char ch : symbols.toCharArray()) labels.add(String.valueOf(ch));
        TracedGrid model = t.table("model", List.of("from", "to"), labels);
        int below = 0;
        for (int column = 0; column < symbols.length(); column++) {
            model.set(FROM, column, below);
            below += counts[column];
            model.set(TO, column, below);
        }
        return model;
    }

    /** The interval of code values low..high that every number still possible lies in, drawn on a number line. */
    public static final class Interval {
        final String symbols;
        final TracedGrid model;
        final int total;
        final TracedPlane line;
        private final Tracer t;
        int low;
        int high;

        public Interval(String symbols, TracedGrid model, Tracer t) {
            this.symbols = symbols;
            this.model = model;
            this.total = model.value(TO, symbols.length() - 1);
            this.t = t;
            this.line = t.plane("number line", Json.parse(
                    "{\"x_min\": 0, \"x_max\": " + WHOLE + ", \"y_min\": 0, \"y_max\": 4, \"x_label\": \"code value\"}"));
            String[] names = {"quarter", "half", "three quarters"};
            int[] guides = {QUARTER, HALF, HALF + QUARTER};
            for (int k = 0; k < guides.length; k++) {
                line.path(names[k], List.of(new double[] {guides[k], 0.0}, new double[] {guides[k], 4.0}), false, "rejected");
                line.add(guides[k], 0.4, String.valueOf(guides[k]), "dot");
            }
            reset();
        }

        /** Start again from the whole range of code values. */
        public void reset() {
            low = 0;
            high = WHOLE - 1;
            show();
        }

        /** Draw the interval as a bar from low to high + 1, and show its ends. */
        public void show() {
            line.path("interval", List.of(
                    new double[] {low, LINE - 0.2}, new double[] {high + 1, LINE - 0.2},
                    new double[] {high + 1, LINE + 0.2}, new double[] {low, LINE + 0.2}), true, "active");
            t.set("interval", low + ".." + high);
        }

        /** Where the given number of counts ends within the interval, rounded down. */
        int boundary(int count) {
            return low + (high - low + 1) * count / total;
        }

        /** Keep the part of the interval that belongs to the symbol in the given column of the model. */
        public void narrow(int column) {
            // Show how the interval divides among the symbols, each in proportion to its count.
            List<double[]> comb = new ArrayList<>();
            comb.add(new double[] {low, SPLIT + 0.4});
            List<Integer> labels = new ArrayList<>();
            for (int k = 0; k < symbols.length(); k++) {
                int left = boundary(model.value(FROM, k));
                int right = boundary(model.value(TO, k));
                comb.add(new double[] {left, SPLIT});
                comb.add(new double[] {right, SPLIT});
                comb.add(new double[] {right, SPLIT + 0.4});
                comb.add(new double[] {right, SPLIT});
                labels.add(line.add((left + right) / 2.0, LABELS, String.valueOf(symbols.charAt(k)), "dot"));
            }
            line.path("split", comb, false, null);
            line.mark(labels.get(column), "path");
            int start = model.get(FROM, column);
            int end = model.get(TO, column);
            int newHigh = boundary(end) - 1;
            low = boundary(start);
            high = newHigh;
            show();
            line.path("split", List.of(), false, null);
            line.removeAll(labels);
        }
    }

    /** Narrow the interval for each symbol of the message; send a bit each time it falls in one half. */
    public static String encode(TracedText message, Interval interval, TracedText bits, Tracer t) {
        int pending = 0; // bits whose value is not known yet: each will be the opposite of the next bit sent
        for (int i = 0; i < message.size(); i++) {
            char ch = message.get(i);
            interval.narrow(interval.symbols.indexOf(ch));
            message.mark(i, "done");
            while (true) {
                if (interval.high < HALF) {
                    pending = send(bits, 0, pending, t); // every number in the interval starts with 0
                } else if (interval.low >= HALF) {
                    pending = send(bits, 1, pending, t); // every number in the interval starts with 1
                    interval.low -= HALF;
                    interval.high -= HALF;
                } else if (interval.low >= QUARTER && interval.high < HALF + QUARTER) {
                    // Astride the middle, and narrow: the first bit is not known yet, but the
                    // second will be its opposite. Zoom in on the middle half and remember that.
                    pending++;
                    t.set("pending", pending);
                    interval.low -= QUARTER;
                    interval.high -= QUARTER;
                } else {
                    break;
                }
                interval.low = 2 * interval.low;
                interval.high = 2 * interval.high + 1;
                interval.show();
            }
        }
        // Two more bits pick a quarter that lies inside the interval, whatever bits come after them.
        pending++;
        send(bits, interval.low < QUARTER ? 0 : 1, pending, t);
        return bits.toString();
    }

    /** Send a bit, then the pending bits, each its opposite. Returns the number still pending: none. */
    private static int send(TracedText bits, int bit, int pending, Tracer t) {
        bits.append(bit + String.valueOf(1 - bit).repeat(pending));
        if (pending > 0) t.set("pending", 0);
        return 0;
    }

    /** The received bits, read one at a time; past the end, the bits are taken to be 0. */
    private static final class Reader {
        private final TracedText bits;
        private int position = 0; // the next bit to read

        Reader(TracedText bits) {
            this.bits = bits;
        }

        int nextBit() {
            int bit = 0;
            if (position < bits.size()) bit = bits.get(position) - '0';
            position++;
            return bit;
        }
    }

    /** Follow the encoder's intervals, choosing at each step the symbol whose part contains the received value. */
    public static String decode(TracedText bits, Interval interval, TracedText decoded, Tracer t) {
        Reader reader = new Reader(bits);
        int value = 0;
        for (int k = 0; k < BITS; k++) value = 2 * value + reader.nextBit();
        int point = interval.line.add(value, LINE, "value", "diamond");
        char end = interval.symbols.charAt(interval.symbols.length() - 1);
        while (true) {
            // Which share of the counts does the value fall in? The same rounding as the encoder's.
            int scaled = ((value - interval.low + 1) * interval.total - 1) / (interval.high - interval.low + 1);
            t.set("scaled", scaled);
            int column = 0;
            while (interval.model.get(TO, column) <= scaled) column++;
            interval.narrow(column);
            decoded.append(String.valueOf(interval.symbols.charAt(column)));
            if (interval.symbols.charAt(column) == end) break;
            while (true) {
                if (interval.high < HALF) {
                    // the lower half: nothing to take away before doubling
                } else if (interval.low >= HALF) {
                    interval.low -= HALF;
                    interval.high -= HALF;
                    value -= HALF;
                } else if (interval.low >= QUARTER && interval.high < HALF + QUARTER) {
                    interval.low -= QUARTER;
                    interval.high -= QUARTER;
                    value -= QUARTER;
                } else {
                    break;
                }
                interval.low = 2 * interval.low;
                interval.high = 2 * interval.high + 1;
                value = 2 * value + reader.nextBit();
                interval.show();
                interval.line.move(point, value, LINE);
            }
        }
        t.set("scaled", null);
        t.note(end + " marks the end of the message: the decoder stops");
        return decoded.toString();
    }

    public static void run(Json input, Tracer t) {
        String symbols = input.get("symbols").asString(); // the last one marks the end of the message
        t.legend("done", "Encoded");
        t.legend("path", "Chosen symbol");
        TracedGrid model = buildModel(symbols, input.get("counts").asIntArray(), t);
        TracedText message = t.text("message", input.get("message").asString());
        TracedText bits = t.text("bits", "");
        Interval interval = new Interval(symbols, model, t);
        encode(message, interval, bits, t);
        t.note(message.size() + " symbols became " + bits.size() + " bits");
        interval.reset();
        TracedText decoded = t.text("decoded", "");
        decode(bits, interval, decoded, t);
    }
}
