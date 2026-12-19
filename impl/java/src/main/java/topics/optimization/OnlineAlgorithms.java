// Online algorithms decide without seeing the future, and are judged by their competitive ratio: how much
// worse they can do than the best decision made in hindsight. Ski rental (rent until the rent paid would reach
// the price, then buy), the secretary problem (watch the first n/e candidates, then take the first better one)
// and paging (least recently used against Belady's offline optimum).
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class OnlineAlgorithms {
    private OnlineAlgorithms() {}

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    static String decimal(double value) {
        long hundredths = (long) Math.floor(Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    // -- Ski rental -----------------------------------------------------------------------------------

    /** What renting at 1 a day and buying on the day the rent would reach the price costs over a season. */
    static int breakEvenCost(int days, int price) {
        return days < price ? days : price - 1 + price;
    }

    static void skiRental(Json input, Tracer t) {
        int price = input.get("price").asInt();
        int days = input.get("days").asInt();
        t.set("price", price);
        TracedPlot chart = t.plot("cost", List.of("rent, then buy", "best in hindsight"), "day", "cost so far",
                new PlotOptions().steps("rent, then buy", "best in hindsight"));
        t.note("Skis cost " + price + " to buy or 1 a day to rent, and nobody knows how long the season will last. "
                + "Rent until the rent paid plus one more day would reach the price, then buy");
        int paid = 0;
        boolean owned = false;
        for (int day = 1; day <= days; day++) {
            t.set("day", day);
            if (!owned) {
                if (paid + 1 < price) {
                    paid += 1;
                    t.set("decision", "rent");
                } else {
                    paid += price;
                    owned = true;
                    t.set("decision", "buy");
                    t.note("Day " + day + ": " + (day - 1) + " days of rent plus one more would reach the price, so buy");
                }
            }
            chart.add("rent, then buy", day, paid);
            chart.add("best in hindsight", day, Math.min(day, price));
        }
        int best = Math.min(days, price);
        t.note("The season lasted " + days + " days. Knowing that, the best choice costs " + best + "; the rule paid " + paid
                + ", " + decimal((double) paid / best) + " times as much");
        // The same rule against every season the future might bring.
        TracedPlot ratios = t.plot("ratio", List.of("rent, then buy", "buy on day 1", "always rent"), "season length (days)",
                "cost / best in hindsight", new PlotOptions().logY());
        ratios.reference("twice the best", 2);
        for (int length = 1; length <= 3 * price; length++) {
            int hindsight = Math.min(length, price);
            ratios.add("rent, then buy", length, (double) breakEvenCost(length, price) / hindsight);
            ratios.add("buy on day 1", length, (double) price / hindsight);
            ratios.add("always rent", length, (double) length / hindsight);
        }
        t.note("Whatever the season, the rule pays at most " + decimal((double) (2 * price - 1) / price) + " times the best: it is "
                + "2-competitive. Buying at once can pay " + price + " times the best, and renting has no limit at all");
    }

    // -- The secretary problem ------------------------------------------------------------------------

    /**
     * Watch the first `skip` candidates without hiring, then hire the first who beats them all (or the last).
     * Returns the position hired.
     */
    static int hire(List<Integer> scores, int skip) {
        int bestSeen = 0;
        for (int i = 0; i < skip; i++) {
            bestSeen = Math.max(bestSeen, scores.get(i));
        }
        for (int i = skip; i < scores.size(); i++) {
            if (scores.get(i) > bestSeen) {
                return i;
            }
        }
        return scores.size() - 1;
    }

    static void secretary(Json input, Tracer t) {
        int n = input.get("n").asInt();
        int trials = input.get("trials").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        int skip = (int) (n * Fmath.exp(-1.0)); // n / e, rounded down
        List<Integer> order = new ArrayList<>(); // scores: n is the best candidate
        for (int score = 1; score <= n; score++) {
            order.add(score);
        }
        prng.shuffle(order);
        int[] shuffled = new int[n];
        for (int i = 0; i < n; i++) {
            shuffled[i] = order.get(i);
        }
        TracedArray candidates = t.array("candidates", shuffled);
        t.set("skip", skip);
        t.note(n + " candidates arrive one at a time, and each must be hired or turned away on the spot. "
                + "Watch the first " + skip + " (n / e) without hiring, then hire the first who beats all of them");
        candidates.range("watched", 0, skip - 1);
        int bestSeen = 0;
        int bestAt = -1;
        for (int i = 0; i < skip; i++) {
            candidates.pointer("now", i);
            int score = candidates.get(i);
            if (score > bestSeen) {
                bestSeen = score;
                bestAt = i;
            }
        }
        candidates.pointer("now", -1);
        if (bestAt >= 0) {
            candidates.mark(bestAt, "pivot");
            t.set("best watched", bestSeen);
        }
        int hired = n - 1;
        for (int i = skip; i < n; i++) {
            candidates.pointer("now", i);
            int score = candidates.get(i);
            if (score > bestSeen) {
                hired = i;
                break;
            }
            candidates.mark(i, "rejected");
        }
        candidates.pointer("now", -1);
        candidates.mark(hired, "target");
        int top = order.indexOf(n);
        if (hired == top) {
            t.note("Hired the candidate at position " + (hired + 1) + ", the best of all " + n);
        } else {
            candidates.mark(top, "path");
            t.note("Hired the candidate at position " + (hired + 1) + ", scoring " + order.get(hired) + "; the best, " + n
                    + ", was at position " + (top + 1));
        }
        // Monte Carlo: how often each rule hires the very best, over many random orders.
        TracedPlot chart = t.plot("chance of hiring the best", List.of("observed"), "candidates watched first",
                "fraction of trials", new PlotOptions().yRange(0, 1));
        chart.reference("1/e", Fmath.exp(-1.0));
        int bestWins = 0;
        int bestSkip = 0;
        for (int watched = 0; watched < n; watched++) {
            int wins = 0;
            for (int trial = 0; trial < trials; trial++) {
                prng.shuffle(order);
                if (order.get(hire(order, watched)) == n) {
                    wins++;
                }
            }
            chart.add("observed", watched, (double) wins / trials);
            if (wins > bestWins) {
                bestWins = wins;
                bestSkip = watched;
            }
        }
        t.note("Over " + trials + " random orders for each rule, watching " + bestSkip + " first did best, hiring the very best "
                + "candidate in " + bestWins + " of " + trials + ". As n grows the best rule watches n / e and wins with "
                + "probability 1/e, whatever the scores");
    }

    // -- Paging ---------------------------------------------------------------------------------------

    /** Requests chosen by someone who watches LRU's frames and always asks for a page it does not hold. */
    static String adversaryRequests(int pages, int frames, int count) {
        List<Integer> held = new ArrayList<>(); // LRU order: least recently used first
        StringBuilder requests = new StringBuilder();
        for (int k = 0; k < count; k++) {
            int page = 0;
            while (held.contains(page)) {
                page++;
            }
            requests.append((char) ('A' + page));
            if (held.size() == frames) {
                held.remove(0);
            }
            held.add(page);
        }
        return requests.toString();
    }

    /** The next position after `now` at which the page is requested, or the length of the list if never. */
    private static int nextUse(String requests, int now, String page) {
        for (int i = now + 1; i < requests.length(); i++) {
            if (requests.charAt(i) == page.charAt(0)) {
                return i;
            }
        }
        return requests.length();
    }

    /** An empty frame if there is one; otherwise LRU's or Belady's choice of page to evict. */
    private static int chooseVictim(String[] held, int[] lastUsed, String requests, int now, int policy) {
        for (int f = 0; f < held.length; f++) {
            if (held[f].isEmpty()) {
                return f;
            }
        }
        int victim = 0;
        for (int f = 1; f < held.length; f++) {
            if (policy == 0) {
                if (lastUsed[f] < lastUsed[victim]) {
                    victim = f;
                }
            } else if (nextUse(requests, now, held[f]) > nextUse(requests, now, held[victim])) {
                victim = f;
            }
        }
        return victim;
    }

    static void paging(Json input, Tracer t) {
        int frames = input.get("frames").asInt();
        boolean given = input.has("requests");
        String requests = given ? input.get("requests").asString()
                : adversaryRequests(frames + 1, frames, input.get("adversary").asInt());
        TracedText text = t.text("requests", requests);
        List<String> columns = new ArrayList<>();
        for (int f = 1; f <= frames; f++) {
            columns.add("frame " + f);
        }
        TracedGrid table = t.table("frames", List.of("LRU", "Belady"), columns);
        TracedPlot chart = t.plot("faults", List.of("LRU", "Belady"), "request", "faults so far",
                new PlotOptions().steps("LRU", "Belady"));
        String[][] held = new String[2][frames]; // per policy
        for (int policy = 0; policy < 2; policy++) {
            Arrays.fill(held[policy], "");
        }
        int[] lastUsed = new int[frames]; // for LRU
        int[] faults = {0, 0};
        int[] loaded = {-1, -1}; // the frame each policy loaded last, to unmark it
        if (given) {
            t.note("LRU evicts the page used longest ago. Belady evicts the page needed furthest in the future, "
                    + "which only an offline policy can know");
        } else {
            t.note("The requests come from an adversary who watches LRU and always asks for the one page of " + (frames + 1)
                    + " it does not hold. Belady sees the whole list in advance");
        }
        for (int now = 0; now < requests.length(); now++) {
            text.pointer("now", now);
            String page = String.valueOf(text.get(now));
            for (int policy = 0; policy < 2; policy++) {
                int frame = -1;
                for (int f = 0; f < frames; f++) {
                    if (held[policy][f].equals(page)) {
                        frame = f;
                    }
                }
                if (frame == -1) {
                    faults[policy]++;
                    frame = chooseVictim(held[policy], lastUsed, requests, now, policy);
                    if (loaded[policy] >= 0) {
                        table.mark(policy, loaded[policy], "idle");
                    }
                    held[policy][frame] = page;
                    table.setText(policy, frame, page);
                    table.mark(policy, frame, "target");
                    loaded[policy] = frame;
                }
                if (policy == 0) {
                    lastUsed[frame] = now + 1;
                }
            }
            chart.add("LRU", now + 1, faults[0]);
            chart.add("Belady", now + 1, faults[1]);
        }
        text.pointer("now", -1);
        t.set("LRU faults", faults[0]);
        t.set("Belady faults", faults[1]);
        t.note("LRU faulted " + faults[0] + " times and Belady " + faults[1] + ". With " + frames + " frames no online policy "
                + "can promise better than " + frames + " times Belady's count, and LRU keeps within that");
    }

    public static void run(Json input, Tracer t) {
        String problem = input.get("problem").asString();
        if (problem.equals("ski rental")) {
            skiRental(input, t);
        } else if (problem.equals("secretary")) {
            t.legend("pivot", "Best watched");
            t.legend("target", "Hired");
            t.legend("rejected", "Turned away");
            t.legend("path", "Best of all");
            secretary(input, t);
        } else {
            t.legend("target", "Just loaded");
            paging(input, t);
        }
    }
}
