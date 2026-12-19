// Hamming code: four data bits protected by three parity bits, so that any single flipped bit can be
// found and put right. The parity bits sit at positions 1, 2 and 4; parity bit p covers every position
// whose number has p in its binary form. The checks that fail on arrival add up to the position of the
// flipped bit. An eighth bit, the parity of all the others, tells one flipped bit from two.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** One codeword on its way from sender to receiver. Positions count from 1; column c is position c + 1. */
public final class HammingCode {
    private static final int[] PARITY = {1, 2, 4}; // positions of the parity bits: the powers of two
    private static final int[] DATA = {3, 5, 6, 7}; // positions of the data bits: all the others
    private static final int OVERALL = 8; // position of the extra parity bit of the extended code
    private static final int BINARY = 0, SENT = 1, RECEIVED = 2, DECODED = 3; // rows of the codeword table

    private final boolean extended;
    private final Tracer t;
    private final int length;
    private final TracedGrid word;
    private final TracedGrid checks;

    public HammingCode(boolean extended, Tracer t) {
        this.extended = extended;
        this.t = t;
        this.length = extended ? 8 : 7;
        List<String> labels = new ArrayList<>(List.of("1 p1", "2 p2", "3 d1", "4 p4", "5 d2", "6 d3", "7 d4"));
        List<String> checkNames = new ArrayList<>(List.of("check 1", "check 2", "check 4"));
        if (extended) {
            labels.add("8 p8");
            checkNames.add("check all");
        }
        this.word = t.table("codeword", List.of("binary", "sent", "received", "decoded"), labels);
        this.checks = t.table("checks", checkNames, List.of("fails"));
        for (int position = 1; position < 8; position++) {
            StringBuilder digits = new StringBuilder();
            for (int p : new int[] {4, 2, 1}) {
                digits.append((position & p) != 0 ? '1' : '0');
            }
            word.setText(BINARY, position - 1, digits.toString());
        }
    }

    /** 1 if an odd number of the given positions hold a 1. */
    private int parity(int row, List<Integer> positions) {
        int odd = 0;
        for (int position : positions) {
            odd ^= word.get(row, position - 1);
        }
        return odd;
    }

    /** The positions from 1 to {@code last} that check p covers, without p itself if asked. */
    private static List<Integer> covered(int p, int last, boolean withItself) {
        List<Integer> positions = new ArrayList<>();
        for (int position = 1; position <= last; position++) {
            if ((position & p) != 0 && (withItself || position != p)) {
                positions.add(position);
            }
        }
        return positions;
    }

    /** Place the data bits, then set each parity bit so that the positions it covers hold an even number of 1s. */
    public int[] encode(int[] data) {
        for (int k = 0; k < DATA.length; k++) {
            word.set(SENT, DATA[k] - 1, data[k]);
        }
        for (int p : PARITY) {
            int bit = parity(SENT, covered(p, 7, false));
            word.set(SENT, p - 1, bit);
        }
        if (extended) {
            int bit = parity(SENT, List.of(1, 2, 3, 4, 5, 6, 7));
            word.set(SENT, OVERALL - 1, bit);
        }
        int[] sent = new int[length];
        for (int c = 0; c < length; c++) {
            sent[c] = word.value(SENT, c);
        }
        return sent;
    }

    /** Copy the codeword to the receiver, flipping the bits at the given positions on the way. */
    public void transmit(int[] flips) {
        for (int c = 0; c < length; c++) {
            word.set(RECEIVED, c, word.value(SENT, c));
        }
        for (int position : flips) {
            word.set(RECEIVED, position - 1, 1 - word.value(RECEIVED, position - 1));
            word.mark(RECEIVED, position - 1, "target");
        }
    }

    /** Run the three checks on the received word. The numbers of the checks that fail, added up. */
    private int syndrome() {
        int total = 0;
        for (int i = 0; i < PARITY.length; i++) {
            int p = PARITY[i];
            int fails = parity(RECEIVED, covered(p, 7, true));
            checks.set(i, 0, fails);
            if (fails != 0) {
                checks.mark(i, 0, "target");
                total += p;
            }
        }
        t.set("syndrome", total);
        return total;
    }

    /** The data bits the receiver settles on, or null if it can tell that it cannot correct the word. */
    public int[] decode() {
        int syndrome = syndrome();
        int wrong = syndrome; // the position the decoder will flip back; 0 for none
        if (extended) {
            int odd = parity(RECEIVED, List.of(1, 2, 3, 4, 5, 6, 7, 8));
            checks.set(3, 0, odd);
            if (odd != 0) {
                checks.mark(3, 0, "target");
                if (syndrome == 0) {
                    wrong = OVERALL; // the three checks pass: the extra parity bit itself was hit
                }
            } else if (syndrome != 0) {
                t.note("The checks point at position " + syndrome + ", but the parity of all eight bits is even: "
                        + "two bits were flipped. Detected, not corrected");
                return null;
            }
        }
        if (wrong == 0) {
            t.note("Every check passes: the word is accepted as it is");
        } else if (wrong == OVERALL) {
            t.note("Only the parity of all eight bits is odd: bit 8 itself was flipped");
        } else {
            List<String> failed = new ArrayList<>();
            for (int p : PARITY) {
                if ((syndrome & p) != 0) {
                    failed.add(String.valueOf(p));
                }
            }
            if (failed.size() == 1) {
                t.note("Only check " + syndrome + " fails: flip bit " + syndrome + " back");
            } else {
                t.note("The failing checks add up to " + String.join(" + ", failed) + " = " + syndrome + ": flip bit "
                        + syndrome + " back");
            }
        }
        for (int c = 0; c < length; c++) {
            int bit = word.value(RECEIVED, c);
            word.set(DECODED, c, c == wrong - 1 ? 1 - bit : bit);
        }
        if (wrong != 0) {
            word.mark(DECODED, wrong - 1, "done");
        }
        int[] data = new int[DATA.length];
        for (int k = 0; k < DATA.length; k++) {
            data[k] = word.value(DECODED, DATA[k] - 1);
        }
        return data;
    }

    private static String bits(int[] values) {
        StringBuilder text = new StringBuilder();
        for (int v : values) {
            text.append(v);
        }
        return text.toString();
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Flipped, or a failing check");
        t.legend("done", "Corrected");
        int[] data = input.get("data").asIntArray();
        int[] flips = input.get("flips").asIntArray();
        HammingCode code = new HammingCode(input.get("extended").asBoolean(), t);
        t.set("data", bits(data));
        t.note("Data bits go to positions 3, 5, 6 and 7. Each parity bit makes the positions it covers hold an even number of 1s");
        code.encode(data);
        if (flips.length > 0) {
            List<String> which = new ArrayList<>();
            for (int position : flips) {
                which.add("bit " + position);
            }
            t.note("In transit, noise flips " + String.join(" and ", which));
        } else {
            t.note("The word arrives as it was sent");
        }
        code.transmit(flips);
        int[] decoded = code.decode();
        if (decoded != null) {
            t.set("decoded data", bits(decoded));
            if (!Arrays.equals(decoded, data)) {
                t.note("Decoded " + bits(decoded) + ", but " + bits(data)
                        + " was sent: with two flips the checks point at a third bit, and the decoder cannot know");
            }
        }
    }
}
