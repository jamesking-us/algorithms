// Prompt caching: every request of an agent session re-sends the whole prompt, block after block.
// The cache remembers the prefixes of earlier requests by their hash. The longest prefix found there
// is billed at the cheap read rate, the rest at the write rate, and the new prefix is stored for the
// next request. An entry that is not read again within the time to live expires.
//
// No language model runs here: the requests are scripted, and a block's text is a short label that
// stands for its content. The prices are illustrative.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class PromptCaching {
    private PromptCaching() {}

    private static final long FNV_OFFSET = 2166136261L;
    private static final long FNV_PRIME = 16777619L;

    private static final int KEY = 0, TOKENS = 1, EXPIRES = 2, READS = 3; // the columns of the cache table
    private static final int READ = 0, WRITTEN = 1, COST = 2, UNCACHED = 3; // the rows of the bill

    public record Block(String name, String text, int tokens) {}

    public record Request(int at, List<Block> blocks) {}

    public record Prices(int input, int cacheWrite, int cacheRead) {}

    /** The total cost of a session with the cache and without it. */
    public record Bill(int total, int uncached) {}

    /** Carry the 32-bit FNV-1a hash h on over the characters of text. The product stays below 2^57. */
    public static long fnv1a(long h, String text) {
        for (int i = 0; i < text.length(); i++) {
            h ^= text.charAt(i);
            h = (h * FNV_PRIME) & 0xFFFFFFFFL;
        }
        return h;
    }

    /** keys[k] is the hash of blocks 0..k together: change one block and every later key changes. */
    private static List<Long> prefixKeys(List<Block> blocks) {
        List<Long> keys = new ArrayList<>();
        long h = FNV_OFFSET;
        for (Block block : blocks) {
            h = fnv1a(h, block.name() + ":" + block.text() + "\n");
            keys.add(h);
        }
        return keys;
    }

    /** The last four hexadecimal digits of a key, to show in a cell. */
    private static String shortKey(long key) {
        String digits = "0123456789abcdef";
        StringBuilder text = new StringBuilder();
        for (int shift = 12; shift >= 0; shift -= 4) {
            text.append(digits.charAt((int) ((key >> shift) & 15)));
        }
        return text.toString();
    }

    /** Stored prefixes by key. Each lives ttl minutes after it was last written or read. */
    private static final class PromptCache {
        private final int ttl;
        private final TracedGrid entries;
        private final Map<Long, Integer> rowOf = new HashMap<>(); // key -> row of the live entry
        private final List<Long> keys = new ArrayList<>(); // by row
        private final List<Integer> expires = new ArrayList<>(); // by row
        private final List<Integer> reads = new ArrayList<>(); // by row

        PromptCache(int ttl, Tracer t) {
            this.ttl = ttl;
            entries = t.table("cache", List.of(), List.of("key", "tokens", "expires", "reads"));
        }

        /** Drop every entry whose time has run out. */
        void expire(int now) {
            for (int row = 0; row < keys.size(); row++) {
                Integer live = rowOf.get(keys.get(row));
                if (live != null && live == row && expires.get(row) <= now) {
                    rowOf.remove(keys.get(row));
                    entries.mark(row, EXPIRES, "rejected");
                }
            }
        }

        /** Is this prefix stored? Reading it keeps it alive for another ttl. */
        boolean read(long key, int now) {
            Integer row = rowOf.get(key);
            if (row == null) {
                return false;
            }
            expires.set(row, now + ttl);
            reads.set(row, reads.get(row) + 1);
            entries.set(row, EXPIRES, expires.get(row));
            entries.set(row, READS, reads.get(row));
            return true;
        }

        /** Store a new prefix. */
        void write(long key, int tokens, int now, String label) {
            int row = entries.addRow(label);
            rowOf.put(key, row);
            keys.add(key);
            expires.add(now + ttl);
            reads.add(0);
            entries.setText(row, KEY, shortKey(key));
            entries.set(row, TOKENS, tokens);
            entries.set(row, EXPIRES, now + ttl);
            entries.set(row, READS, 0);
        }
    }

    /** Bill every request with the cache. Return the total cost with it and without it. */
    public static Bill serve(List<Request> requests, Prices prices, int ttl, Tracer t) {
        List<Block> longest = requests.get(0).blocks();
        for (Request request : requests) {
            if (request.blocks().size() > longest.size()) {
                longest = request.blocks();
            }
        }
        List<String> positions = new ArrayList<>();
        for (int k = 0; k < longest.size(); k++) {
            positions.add((k + 1) + " " + longest.get(k).name());
        }
        List<String> numbers = new ArrayList<>();
        for (int c = 0; c < requests.size(); c++) {
            numbers.add(String.valueOf(c + 1));
        }
        TracedGrid prompt = t.table("prompt", positions, numbers);
        TracedGrid bill = t.table("bill", List.of("tokens read", "tokens written", "cost", "cost uncached"), numbers);
        PromptCache cache = new PromptCache(ttl, t);
        TracedPlot chart = t.plot("total cost", List.of("with cache", "without cache"), "request", "cost");
        int total = 0;
        int totalUncached = 0;
        int tokensRead = 0;
        int tokensSent = 0;
        for (int c = 0; c < requests.size(); c++) {
            int now = requests.get(c).at();
            List<Block> blocks = requests.get(c).blocks();
            t.set("minute", now);
            cache.expire(now);
            for (int k = 0; k < blocks.size(); k++) {
                prompt.set(k, c, blocks.get(k).tokens());
            }
            List<Long> keys = prefixKeys(blocks);

            // The longest stored prefix: try the whole request first, then one block fewer each time.
            int hit = blocks.size();
            while (hit > 0) {
                prompt.get(hit - 1, c);
                if (cache.read(keys.get(hit - 1), now)) {
                    break;
                }
                hit--;
            }
            int read = 0;
            int written = 0;
            for (int k = 0; k < blocks.size(); k++) {
                if (k < hit) {
                    read += blocks.get(k).tokens();
                    prompt.mark(k, c, "done");
                } else {
                    written += blocks.get(k).tokens();
                    prompt.mark(k, c, "frontier");
                }
            }
            if (hit < blocks.size()) {
                cache.write(keys.get(keys.size() - 1), read + written, now, "request " + (c + 1));
            }
            if (hit == 0 && c > 0) {
                t.note("Request " + (c + 1) + ": no stored prefix matches, not even the first block alone. "
                        + "All " + written + " tokens are written again");
            }

            int cost = read * prices.cacheRead() + written * prices.cacheWrite();
            int uncached = (read + written) * prices.input();
            bill.set(READ, c, read);
            bill.set(WRITTEN, c, written);
            bill.set(COST, c, cost);
            bill.set(UNCACHED, c, uncached);
            total += cost;
            totalUncached += uncached;
            tokensRead += read;
            tokensSent += read + written;
            chart.add("with cache", c + 1, total);
            chart.add("without cache", c + 1, totalUncached);
            t.set("cache hit rate", (100 * tokensRead / tokensSent) + "%");
        }
        t.set("total cost", total);
        t.set("total cost uncached", totalUncached);
        return new Bill(total, totalUncached);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Cache read");
        t.legend("frontier", "Cache write");
        t.legend("rejected", "Expired");
        List<Request> requests = new ArrayList<>();
        for (Json item : input.get("requests").asList()) {
            List<Block> blocks = new ArrayList<>();
            for (Json b : item.get("blocks").asList()) {
                blocks.add(new Block(b.get(0).asString(), b.get(1).asString(), b.get(2).asInt()));
            }
            requests.add(new Request(item.get("at").asInt(), blocks));
        }
        Json p = input.get("prices");
        Prices prices = new Prices(p.get("input").asInt(), p.get("cache_write").asInt(), p.get("cache_read").asInt());
        serve(requests, prices, input.get("ttl").asInt(), t);
    }
}
