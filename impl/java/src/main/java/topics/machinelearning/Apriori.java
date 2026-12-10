// Apriori: find the sets of items often bought together, one size at a time, and the rules they imply.
//
// The support of an itemset is the number of transactions that contain all of it. Every subset of a frequent
// itemset is frequent too, so the candidates of size k + 1 are built only by joining frequent itemsets of size
// k, and a candidate is dropped without counting if any of its subsets of size k is infrequent. The surviving
// candidates are counted in one pass over the transactions. From each frequent itemset I, a rule A -> I - A
// is reported when its confidence, support(I) / support(A), is high enough.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Apriori {
    private Apriori() {}

    /** The frequent itemsets, in the order found, with their supports. */
    public record Found(List<List<Integer>> itemsets, List<Integer> supports) {}

    private static String nameOf(List<Integer> itemset, List<String> items) {
        List<String> names = new ArrayList<>();
        for (int i : itemset) {
            names.add(items.get(i));
        }
        return String.join("", names);
    }

    /** Whether a transaction holds every item of the set; stops at the first item missing. */
    private static boolean contains(TracedGrid transactions, int row, List<Integer> itemset) {
        for (int item : itemset) {
            if (transactions.get(row, item) == 0) {
                return false;
            }
        }
        return true;
    }

    /** Join two frequent itemsets of size k that agree on all but their last item into one of size k + 1. */
    private static List<List<Integer>> candidatesFrom(List<List<Integer>> frequent) {
        List<List<Integer>> joined = new ArrayList<>();
        for (int a = 0; a < frequent.size(); a++) {
            for (int b = a + 1; b < frequent.size(); b++) {
                List<Integer> first = frequent.get(a);
                List<Integer> second = frequent.get(b);
                if (first.subList(0, first.size() - 1).equals(second.subList(0, second.size() - 1))) {
                    List<Integer> candidate = new ArrayList<>(first);
                    candidate.add(second.get(second.size() - 1));
                    joined.add(candidate);
                }
            }
        }
        return joined;
    }

    /** The Apriori test: drop one item at a time; every such subset must have been frequent. */
    private static boolean hasInfrequentSubset(List<Integer> candidate, List<List<Integer>> frequent) {
        for (int skip = 0; skip < candidate.size(); skip++) {
            List<Integer> subset = new ArrayList<>(candidate);
            subset.remove(skip);
            if (!frequent.contains(subset)) {
                return true;
            }
        }
        return false;
    }

    /**
     * Find every itemset bought together in at least minSupport transactions, with its support. Bucket k - 1
     * collects the frequent itemsets of size k; the last bucket collects the rejected candidates.
     */
    public static Found apriori(TracedGrid transactions, TracedBuckets itemsets, Tracer t, List<String> items, int minSupport) {
        int rejected = itemsets.count() - 1;
        int key = 0; // every candidate gets its own key; the bucket shows its label instead
        List<List<Integer>> found = new ArrayList<>();
        List<Integer> supports = new ArrayList<>();
        List<List<Integer>> candidates = new ArrayList<>();
        for (int i = 0; i < items.size(); i++) {
            candidates.add(List.of(i));
        }
        List<List<Integer>> previous = new ArrayList<>(); // the frequent itemsets one item smaller than the candidates
        int size = 1;
        while (!candidates.isEmpty()) {
            t.set("size", size);
            List<List<Integer>> frequent = new ArrayList<>();
            for (List<Integer> candidate : candidates) {
                String label = nameOf(candidate, items);
                if (size > 1 && hasInfrequentSubset(candidate, previous)) {
                    itemsets.put(rejected, key, label); // never counted
                    key++;
                    continue;
                }
                int bucket = size - 1;
                itemsets.put(bucket, key, 0, label);
                int slot = itemsets.size(bucket) - 1;
                int support = 0;
                for (int row = 0; row < transactions.rows(); row++) {
                    if (contains(transactions, row, candidate)) {
                        support++;
                        itemsets.setValue(bucket, slot, support);
                    }
                }
                if (support >= minSupport) {
                    frequent.add(candidate);
                    supports.add(support);
                } else {
                    itemsets.remove(bucket, slot);
                    itemsets.put(rejected, key, support, label);
                }
                key++;
            }
            found.addAll(frequent);
            previous = frequent;
            size++;
            if (size > rejected) {
                break; // no transaction is longer than this: no bigger itemset can be frequent
            }
            candidates = candidatesFrom(frequent);
        }
        return new Found(found, supports);
    }

    /** Every rule A -> B with A and B disjoint, A + B frequent and confidence (in whole percent) high enough. */
    public static int rules(Found found, List<String> items, int minConfidence, TracedBuckets board) {
        int count = 0;
        for (int f = 0; f < found.itemsets().size(); f++) {
            List<Integer> itemset = found.itemsets().get(f);
            int k = itemset.size();
            if (k < 2) {
                continue;
            }
            for (int mask = 1; mask < (1 << k) - 1; mask++) {
                List<Integer> given = new ArrayList<>();
                List<Integer> then = new ArrayList<>();
                for (int i = 0; i < k; i++) {
                    if ((mask & (1 << i)) != 0) {
                        given.add(itemset.get(i));
                    } else {
                        then.add(itemset.get(i));
                    }
                }
                int confidence = found.supports().get(f) * 100 / found.supports().get(found.itemsets().indexOf(given));
                if (confidence >= minConfidence) {
                    board.put(0, count, confidence, nameOf(given, items) + "->" + nameOf(then, items));
                    count++;
                }
            }
        }
        return count;
    }

    public static void run(Json input, Tracer t) {
        List<String> items = new ArrayList<>();
        for (Json item : input.get("items").asList()) {
            items.add(item.asString());
        }
        List<String> rows = new ArrayList<>();
        List<String> rowLabels = new ArrayList<>();
        int longest = 1;
        for (Json basket : input.get("transactions").asList()) {
            List<String> bought = new ArrayList<>();
            for (Json item : basket.asList()) {
                bought.add(item.asString());
            }
            List<String> cells = new ArrayList<>();
            for (String item : items) {
                cells.add(bought.contains(item) ? "1" : "null");
            }
            rows.add("[" + String.join(", ", cells) + "]");
            rowLabels.add("\"T" + (rowLabels.size() + 1) + "\"");
            longest = Math.max(longest, bought.size());
        }
        List<String> colLabels = new ArrayList<>();
        for (String item : items) {
            colLabels.add("\"" + item + "\"");
        }
        TracedGrid transactions = t.grid("transactions", Json.parse("{\"values\": [" + String.join(", ", rows)
                + "], \"row_labels\": [" + String.join(", ", rowLabels) + "], \"col_labels\": [" + String.join(", ", colLabels) + "]}"));
        List<String> labels = new ArrayList<>();
        for (int k = 1; k <= longest; k++) {
            labels.add("size " + k);
        }
        labels.add("rejected");
        TracedBuckets itemsets = t.buckets("itemsets", labels.size(), labels);
        TracedBuckets board = t.buckets("rules", 1, List.of("confidence %"));
        int minSupport = input.get("min_support").asInt();
        t.set("min support", minSupport);
        Found found = apriori(transactions, itemsets, t, items, minSupport);
        int minConfidence = input.get("min_confidence").asInt();
        t.set("min confidence %", minConfidence);
        rules(found, items, minConfidence, board);
    }
}
