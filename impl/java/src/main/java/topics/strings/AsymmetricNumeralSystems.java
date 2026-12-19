// Asymmetric numeral systems (rANS): the whole message lives in one integer, the state. Coding a
// symbol of frequency f out of a total M multiplies the state by about M / f, so it gains about
// log2(M / f) bits; renormalising shifts low bits out to a stream so the state stays small.
//
// The encoder works through the message backwards and the decoder pops the symbols off forwards,
// reading the shifted-out bits back in the opposite order, like a stack. Everything is integer
// arithmetic: frequencies out of a small total, a state below 2 * LOWER.
package topics.strings;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class AsymmetricNumeralSystems {
    private AsymmetricNumeralSystems() {}

    private static final int FREQ = 0, START = 1, HUFFMAN = 2; // the rows of the model
    private static final int SCALE = 2; // the state is kept in [LOWER, 2 * LOWER) with LOWER = SCALE * total

    /** The value in binary digits, most significant first. */
    public static String binary(int value) {
        StringBuilder digits = new StringBuilder();
        while (value > 0) {
            digits.insert(0, value % 2);
            value /= 2;
        }
        return digits.length() > 0 ? digits.toString() : "0";
    }

    /**
     * The code length of each symbol in a Huffman code for these frequencies, for comparison.
     * Merge the two lightest groups until one is left; every merge adds a bit to each symbol in
     * them. Ties go to the group that comes first.
     */
    public static int[] huffmanLengths(int[] freqs) {
        List<List<Integer>> groups = new ArrayList<>();
        List<Integer> weights = new ArrayList<>();
        for (int s = 0; s < freqs.length; s++) {
            groups.add(new ArrayList<>(List.of(s)));
            weights.add(freqs[s]);
        }
        int[] lengths = new int[freqs.length];
        while (groups.size() > 1) {
            int a = 0;
            for (int g = 1; g < groups.size(); g++) {
                if (weights.get(g) < weights.get(a)) a = g;
            }
            int b = a == 0 ? 1 : 0;
            for (int g = 0; g < groups.size(); g++) {
                if (g != a && weights.get(g) < weights.get(b)) b = g;
            }
            int first = Math.min(a, b), second = Math.max(a, b);
            for (int s : groups.get(a)) lengths[s]++;
            for (int s : groups.get(b)) lengths[s]++;
            groups.get(first).addAll(groups.get(second));
            weights.set(first, weights.get(first) + weights.get(second));
            groups.remove(second);
            weights.remove(second);
        }
        for (int s = 0; s < lengths.length; s++) lengths[s] = Math.max(lengths[s], 1);
        return lengths;
    }

    /** Each symbol's frequency, where its slots start, and its Huffman code length. */
    public static TracedGrid buildModel(String symbols, int[] freqs, Tracer t) {
        List<String> labels = new ArrayList<>();
        for (char ch : symbols.toCharArray()) labels.add(String.valueOf(ch));
        TracedGrid model = t.table("model", List.of("freq", "start", "Huffman bits"), labels);
        int[] lengths = huffmanLengths(freqs);
        int below = 0;
        for (int column = 0; column < symbols.length(); column++) {
            model.set(FREQ, column, freqs[column]);
            model.set(START, column, below);
            model.set(HUFFMAN, column, lengths[column]);
            below += freqs[column];
        }
        return model;
    }

    /** Push the symbols onto the state, last symbol first. Returns the final state. */
    public static int encode(TracedText message, String symbols, TracedGrid model, int total, TracedText slots,
            TracedText state, TracedText bits, Tracer t) {
        int lower = SCALE * total;
        int x = lower;
        for (int i = message.size() - 1; i >= 0; i--) {
            int column = symbols.indexOf(message.get(i));
            int f = model.get(FREQ, column);
            int start = model.get(START, column);
            // Renormalise: shift bits out until coding the symbol will land in [lower, 2 * lower).
            while (x >= 2 * SCALE * f) {
                int bit = x % 2;
                x /= 2;
                state.remove(state.size() - 1);
                bits.append(String.valueOf(bit));
            }
            // The symbol's x-th slot: x / f full rounds of the total, then slot x % f of its own.
            x = (x / f) * total + start + x % f;
            state.splice(0, state.size(), binary(x));
            slots.pointer("slot", x % total);
            t.set("state", x);
            message.mark(i, "done");
        }
        return x;
    }

    /** Pop the symbols off the state, first symbol first, reading bits back in from the end of the stream. */
    public static int decode(int x, int count, String symbols, TracedGrid model, int total, TracedText slots,
            TracedText state, TracedText bits, TracedText decoded, Tracer t) {
        int lower = SCALE * total;
        for (int k = 0; k < count; k++) {
            int slot = x % total;
            slots.pointer("slot", slot);
            char symbol = slots.get(slot); // the slot says which symbol was pushed last
            int column = symbols.indexOf(symbol);
            int f = model.get(FREQ, column);
            int start = model.get(START, column);
            x = f * (x / total) + slot - start;
            state.splice(0, state.size(), binary(x));
            decoded.append(String.valueOf(symbol));
            while (x < lower) {
                int bit = bits.peek(bits.size() - 1) - '0';
                bits.remove(bits.size() - 1);
                x = 2 * x + bit;
                state.append(String.valueOf(bit));
            }
            t.set("state", x);
        }
        return x;
    }

    /** The number to two decimal places, written the same way in every language. */
    public static String decimal(double value) {
        int hundredths = (int) (value * 100.0 + 0.5);
        return (hundredths / 100) + "." + (hundredths % 100 / 10) + (hundredths % 10);
    }

    public static void run(Json input, Tracer t) {
        String symbols = input.get("symbols").asString();
        int[] freqs = input.get("freqs").asIntArray();
        t.legend("done", "Coded");
        TracedGrid model = buildModel(symbols, freqs, t);
        int total = 0;
        for (int f : freqs) total += f;
        StringBuilder allSlots = new StringBuilder();
        for (int s = 0; s < symbols.length(); s++) {
            allSlots.append(String.valueOf(symbols.charAt(s)).repeat(freqs[s]));
        }
        TracedText slots = t.text("slots", allSlots.toString());
        TracedText message = t.text("message", input.get("message").asString());
        TracedText state = t.text("state", binary(SCALE * total));
        TracedText bits = t.text("bits", "");
        t.set("state", SCALE * total);
        int x = encode(message, symbols, model, total, slots, state, bits, t);

        // Sizes: the bits shifted out, plus the final state without its leading 1, which is always there.
        int stateBits = binary(SCALE * total).length() - 1;
        int ans = bits.size() + stateBits;
        int huffman = 0;
        double entropy = 0.0;
        for (char ch : message.toString().toCharArray()) {
            int column = symbols.indexOf(ch);
            huffman += model.value(HUFFMAN, column);
            entropy += (Fmath.log(total) - Fmath.log(freqs[column])) / Fmath.log(2.0);
        }
        t.set("rANS bits", ans);
        t.set("Huffman bits", huffman);
        t.set("entropy", decimal(entropy));
        t.note(message.size() + " symbols: " + bits.size() + " bits shifted out and " + stateBits
                + " for the state, " + ans + " in all; Huffman needs " + huffman + ", the entropy is "
                + decimal(entropy));

        TracedText decoded = t.text("decoded", "");
        x = decode(x, message.size(), symbols, model, total, slots, state, bits, decoded, t);
        t.note("The state is back at " + x + ", where encoding began, and every bit has been read back");
    }
}
