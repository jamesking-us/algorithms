// LZ77 compression: replace a stretch of text that occurred a little earlier with a reference back to it.
package topics.strings;

import algoviz.Json;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Lz77Compression {
    private Lz77Compression() {}

    /** How far back a match may start; real compressors look back tens of thousands of characters. */
    public static final int WINDOW = 8;

    /**
     * A token says: copy {@code length} characters starting {@code offset} back from the end of
     * what has been written so far, then write the character {@code literal}.
     */
    public record Token(int offset, int length, char literal) {
        /** The token as it is shown in the output. */
        public String written() {
            return "(" + offset + "," + length + "," + literal + ")";
        }
    }

    /** Turn the text into tokens, each a copy of something in the window followed by one new character. */
    public static List<Token> compress(TracedText source, TracedText output) {
        int n = source.size();
        List<Token> tokens = new ArrayList<>();
        int position = 0; // everything before this is encoded
        while (position < n) {
            if (position > 0) source.range("window", Math.max(0, position - WINDOW), position - 1);
            // Find the longest stretch starting in the window that repeats what starts at position.
            // It may run on past position, into the very text it is being compared with.
            int limit = n - 1 - position; // the last character is kept back to end the token
            int bestOffset = 0;
            int bestLength = 0;
            for (int offset = 1; offset <= Math.min(WINDOW, position); offset++) { // nearest first, so that it wins a tie
                int length = 0;
                while (length < limit && source.equal(position - offset + length, source, position + length)) length++;
                if (length > bestLength) {
                    bestOffset = offset;
                    bestLength = length;
                }
            }
            if (bestLength > 0) {
                source.range("match", position - bestOffset, position - bestOffset + bestLength - 1);
            }
            char literal = source.get(position + bestLength);
            Token token = new Token(bestOffset, bestLength, literal);
            tokens.add(token);
            output.append(token.written());
            for (int i = position; i <= position + bestLength; i++) source.mark(i, "done");
            if (bestLength > 0) source.range("match", 0, -1);
            position += bestLength + 1;
        }
        if (n > 1) source.range("window", 0, -1);
        return tokens;
    }

    /** Rebuild the text from the tokens. */
    public static String decompress(List<Token> tokens, TracedText output, TracedText decoded) {
        int at = 0; // where the current token starts in the output
        for (Token token : tokens) {
            int width = token.written().length();
            output.range("token", at, at + width - 1);
            at += width;
            for (int k = 0; k < token.length(); k++) {
                // One character at a time: when length > offset this reads characters written a moment ago.
                char ch = decoded.get(decoded.size() - token.offset());
                decoded.append(String.valueOf(ch));
            }
            decoded.append(String.valueOf(token.literal()));
        }
        return decoded.toString();
    }

    public static void run(Json input, Tracer t) {
        TracedText source = t.text("input", input.get("text").asString());
        TracedText output = t.text("output", "");
        List<Token> tokens = compress(source, output);
        TracedText decoded = t.text("decoded", "");
        decompress(tokens, output, decoded);
    }
}
