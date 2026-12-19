// Content-defined chunking: cut a stream of bytes into chunks where the content says so, not every
// so many bytes. A rolling hash of the last few bytes is kept as the scan moves along, and a chunk ends
// wherever the low bits of that hash are all zero, subject to a smallest and a largest chunk size. Chunks
// are stored under their hash, so a chunk seen before costs nothing. Insert one byte into the data and
// fixed-size chunks all shift and change; content-defined cuts stay where the bytes that caused them are,
// and only the chunk around the edit is new.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ContentDefinedChunking {
    private ContentDefinedChunking() {}

    private static final int BASE = 31; // the rolling hash treats the window as a number written in this base
    private static final int MODULUS = 65521; // and keeps it below this prime

    /**
     * 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits. Java has no
     * unsigned 32-bit type, so the hash is held in a long.
     */
    public static long fnv1a(String text) {
        long h = 2166136261L;
        for (int i = 0; i < text.length(); i++) {
            h ^= text.charAt(i);
            h = (h * 16777619L) % 4294967296L;
        }
        return h;
    }

    /** A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits. */
    public static String hex4(long h) {
        int folded = (int) ((h >> 16) ^ (h % 65536));
        String digits = "0123456789abcdef";
        StringBuilder out = new StringBuilder();
        for (int shift = 12; shift >= 0; shift -= 4) {
            out.append(digits.charAt((folded >> shift) % 16));
        }
        return out.toString();
    }

    /**
     * End a chunk: data[start..end). On the strip a bar goes in after it; the strip already holds one bar
     * for every earlier chunk.
     */
    private static void cut(TracedText strip, List<String> chunks, String data, int start, int end) {
        strip.insert(end + chunks.size(), "|");
        chunks.add(data.substring(start, end));
    }

    /** Cut every `size` bytes. */
    public static List<String> fixedSize(String data, int size, TracedText strip) {
        List<String> chunks = new ArrayList<>();
        int start = 0;
        while (start < data.length()) {
            int end = Math.min(start + size, data.length());
            cut(strip, chunks, data, start, end);
            start = end;
        }
        return chunks;
    }

    /**
     * Cut after each byte at which the hash of the last `window` bytes has no bit of `mask` set, but never
     * before a chunk has `smallest` bytes, and always when it has `largest`.
     */
    public static List<String> contentDefined(String data, int window, int mask, int smallest, int largest,
            TracedText strip, Tracer t) {
        List<String> chunks = new ArrayList<>();
        int top = 1; // BASE to the power window - 1: the weight of the byte that leaves the window
        for (int k = 0; k < window - 1; k++) {
            top = (top * BASE) % MODULUS;
        }
        int h = 0;
        int start = 0;
        for (int i = 0; i < data.length(); i++) {
            if (i >= window) { // the oldest byte leaves the window
                h = (h + MODULUS - (data.charAt(i - window) * top) % MODULUS) % MODULUS;
            }
            h = (h * BASE + data.charAt(i)) % MODULUS; // the new byte enters
            strip.range("window", Math.max(i - window + 1, start) + chunks.size(), i + chunks.size());
            t.set("window hash", h);
            int length = i + 1 - start;
            if (length >= largest || (length >= smallest && (h & mask) == 0) || i + 1 == data.length()) {
                cut(strip, chunks, data, start, i + 1);
                start = i + 1;
            }
        }
        strip.range("window", 0, -1);
        return chunks;
    }

    /**
     * Look each chunk up in the store by its hash. Return how many bytes are in chunks the store does not
     * have, which is what a backup or a transfer of the new version costs.
     */
    public static int storeAgain(List<String> chunks, List<Long> stored, TracedText strip, Tracer t) {
        int newBytes = 0;
        int at = 0; // where the chunk starts on the strip
        for (String chunk : chunks) {
            long h = fnv1a(chunk);
            t.set("chunk", chunk);
            t.set("chunk hash", hex4(h));
            boolean known = stored.contains(h);
            if (!known) {
                newBytes += chunk.length();
            }
            for (int k = 0; k < chunk.length(); k++) {
                strip.mark(at + k, known ? "done" : "target");
            }
            at += chunk.length() + 1;
        }
        return newBytes;
    }

    private static int newChunks(List<String> chunks, List<Long> stored) {
        int fresh = 0;
        for (String chunk : chunks) {
            if (!stored.contains(fnv1a(chunk))) {
                fresh++;
            }
        }
        return fresh;
    }

    private static List<Long> hashes(List<String> chunks) {
        List<Long> stored = new ArrayList<>();
        for (String chunk : chunks) {
            stored.add(fnv1a(chunk));
        }
        return stored;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Chunk already stored");
        t.legend("target", "New chunk: has to be stored");
        String before = input.get("before").asString();
        String after = input.get("after").asString();
        int size = input.get("fixed_size").asInt();
        int window = input.get("window").asInt();
        int mask = input.get("mask").asInt();
        int smallest = input.get("min_size").asInt();
        int largest = input.get("max_size").asInt();
        boolean edited = !after.isEmpty();
        TracedText fixedBefore = t.text("fixed, before", before);
        TracedText fixedAfter = edited ? t.text("fixed, after", after) : null;
        TracedText contentBefore = t.text("content, before", before);
        TracedText contentAfter = edited ? t.text("content, after", after) : null;

        List<String> chunks = fixedSize(before, size, fixedBefore);
        t.set("fixed-size chunks", chunks.size());
        int fixedCost = 0;
        if (fixedAfter != null) {
            List<Long> stored = hashes(chunks);
            List<String> again = fixedSize(after, size, fixedAfter);
            fixedCost = storeAgain(again, stored, fixedAfter, t);
            int fixedNew = newChunks(again, stored);
            t.note("Cut every " + size + " bytes, the store lacks " + fixedNew + " of the " + again.size()
                    + " chunks of the new version: " + fixedCost + " of its " + after.length()
                    + " bytes have to be stored again");
        }

        chunks = contentDefined(before, window, mask, smallest, largest, contentBefore, t);
        t.set("content-defined chunks", chunks.size());
        if (contentAfter == null) {
            int forced = 0;
            int shortest = before.length(); // no chunk is longer than the data, and with no data both are 0
            int longest = 0;
            for (String chunk : chunks) {
                if (chunk.length() == largest) {
                    forced++;
                }
                shortest = Math.min(shortest, chunk.length());
                longest = Math.max(longest, chunk.length());
            }
            t.note("The same " + before.length() + " bytes cut where the data says so: " + chunks.size()
                    + " chunks, between " + shortest + " and " + longest + " bytes long. Chunks cut only "
                    + "because they reached the largest size allowed, " + largest + ": " + forced);
            return;
        }
        List<Long> stored = hashes(chunks);
        List<String> again = contentDefined(after, window, mask, smallest, largest, contentAfter, t);
        int cost = storeAgain(again, stored, contentAfter, t);
        int fresh = newChunks(again, stored);
        t.note("Cut by content, the store lacks " + fresh + " of the " + again.size() + " chunks: " + cost + " of "
                + after.length() + " bytes have to be stored again, against " + fixedCost
                + " with fixed-size chunks");
    }
}
