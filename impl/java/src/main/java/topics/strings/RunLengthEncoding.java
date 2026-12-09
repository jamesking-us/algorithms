// Run-length encoding: write each run of a repeated character as its length followed by the character.
package topics.strings;

import algoviz.Json;
import algoviz.TracedText;
import algoviz.Tracer;

public final class RunLengthEncoding {
    private RunLengthEncoding() {}

    /**
     * Replace every run of equal characters with its length in decimal and the character.
     *
     * <p>The text must not contain digits, or the decoder could not tell a count from a character.
     */
    public static String encode(TracedText source, TracedText encoded) {
        int n = source.size();
        int start = 0; // where the current run begins
        while (start < n) {
            char ch = source.get(start);
            int length = 1;
            while (start + length < n && source.equal(start + length, source, start)) length++;
            source.range("run", start, start + length - 1);
            encoded.append(length + String.valueOf(ch));
            for (int i = start; i < start + length; i++) source.mark(i, "done");
            start += length;
        }
        if (n > 0) source.range("run", 0, -1);
        return encoded.toString();
    }

    /** Read a count, digit by digit, then the character it applies to, and write the run out again. */
    public static String decode(TracedText encoded, TracedText decoded, Tracer t) {
        int count = 0;
        int token = 0; // where the current count begins
        for (int k = 0; k < encoded.size(); k++) {
            char ch = encoded.get(k);
            if (ch >= '0' && ch <= '9') {
                count = count * 10 + (ch - '0');
                t.set("count", count);
            } else {
                encoded.range("token", token, k);
                decoded.append(String.valueOf(ch).repeat(count));
                count = 0;
                token = k + 1;
            }
        }
        if (encoded.size() > 0) encoded.range("token", 0, -1);
        return decoded.toString();
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Encoded");
        TracedText source = t.text("input", input.get("text").asString());
        TracedText encoded = t.text("encoded", "");
        encode(source, encoded);
        TracedText decoded = t.text("decoded", "");
        decode(encoded, decoded, t);
        t.set("count", null);
        t.note(source.size() + " characters became " + encoded.size());
    }
}
