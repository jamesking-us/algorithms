"""Apriori: find the sets of items often bought together, one size at a time, and the rules they imply.

The support of an itemset is the number of transactions that contain all of it. Every subset of a frequent
itemset is frequent too, so the candidates of size k + 1 are built only by joining frequent itemsets of size
k, and a candidate is dropped without counting if any of its subsets of size k is infrequent. The surviving
candidates are counted in one pass over the transactions. From each frequent itemset I, a rule A -> I - A
is reported when its confidence, support(I) / support(A), is high enough.
"""

from algoviz import TracedBuckets, TracedGrid, Tracer


def name_of(itemset: list[int], items: list[str]) -> str:
    """The items are short codes (one letter each in the examples), written side by side: MBJ."""
    return "".join(items[i] for i in itemset)


def contains(transactions: TracedGrid, row: int, itemset: list[int]) -> bool:
    """Whether a transaction holds every item of the set; stops at the first item missing."""
    for item in itemset:
        if transactions.get(row, item) == 0:
            return False
    return True


def candidates_from(frequent: list[list[int]]) -> list[list[int]]:
    """Join two frequent itemsets of size k that agree on all but their last item into one of size k + 1."""
    joined = []
    for a in range(len(frequent)):
        for b in range(a + 1, len(frequent)):
            if frequent[a][:-1] == frequent[b][:-1]:
                joined.append(frequent[a] + [frequent[b][-1]])
    return joined


def has_infrequent_subset(candidate: list[int], frequent: list[list[int]]) -> bool:
    """The Apriori test: drop one item at a time; every such subset must have been frequent."""
    for skip in range(len(candidate)):
        subset = candidate[:skip] + candidate[skip + 1:]
        if subset not in frequent:
            return True
    return False


def apriori(
    transactions: TracedGrid, itemsets: TracedBuckets, t: Tracer, items: list[str], min_support: int
) -> tuple[list[list[int]], list[int]]:
    """Find every itemset bought together in at least min_support transactions, with its support.

    Bucket k - 1 collects the frequent itemsets of size k; the last bucket collects the rejected candidates.
    """
    rejected = itemsets.count() - 1
    key = 0  # every candidate gets its own key; the bucket shows its label instead
    found = []
    supports = []
    candidates = [[i] for i in range(len(items))]
    previous = []  # the frequent itemsets one item smaller than the candidates
    size = 1
    while candidates:
        t.set("size", size)
        frequent = []
        for candidate in candidates:
            label = name_of(candidate, items)
            if size > 1 and has_infrequent_subset(candidate, previous):
                itemsets.put(rejected, key, label=label)  # never counted
                key += 1
                continue
            bucket = size - 1
            itemsets.put(bucket, key, 0, label=label)
            slot = itemsets.size(bucket) - 1
            support = 0
            for row in range(transactions.rows()):
                if contains(transactions, row, candidate):
                    support += 1
                    itemsets.set_value(bucket, slot, support)
            if support >= min_support:
                frequent.append(candidate)
                supports.append(support)
            else:
                itemsets.remove(bucket, slot)
                itemsets.put(rejected, key, support, label=label)
            key += 1
        found.extend(frequent)
        previous = frequent
        size += 1
        if size > rejected:
            break  # no transaction is longer than this: no bigger itemset can be frequent
        candidates = candidates_from(frequent)
    return found, supports


def rules(
    found: list[list[int]], supports: list[int], items: list[str], min_confidence: int, board: TracedBuckets
) -> list[tuple[list[int], list[int], int]]:
    """Every rule A -> B with A and B disjoint, A + B frequent and confidence (in whole percent) high enough."""
    out = []
    for f in range(len(found)):
        itemset = found[f]
        if len(itemset) < 2:
            continue
        for mask in range(1, (1 << len(itemset)) - 1):
            given = [itemset[i] for i in range(len(itemset)) if mask & (1 << i)]
            then = [itemset[i] for i in range(len(itemset)) if not mask & (1 << i)]
            confidence = supports[f] * 100 // supports[found.index(given)]
            if confidence >= min_confidence:
                board.put(0, len(out), confidence, label=name_of(given, items) + "->" + name_of(then, items))
                out.append((given, then, confidence))
    return out


def run(input: dict, t: Tracer) -> None:
    items = input["items"]
    baskets = input["transactions"]
    values = [[1 if item in basket else None for item in items] for basket in baskets]
    transactions = t.grid("transactions", {"values": values, "row_labels": [f"T{r + 1}" for r in range(len(baskets))],
                                           "col_labels": items})
    longest = max(1, max(len(basket) for basket in baskets))
    labels = [f"size {k}" for k in range(1, longest + 1)] + ["rejected"]
    itemsets = t.buckets("itemsets", len(labels), labels)
    board = t.buckets("rules", 1, ["confidence %"])
    t.set("min support", input["min_support"])
    found, supports = apriori(transactions, itemsets, t, items, input["min_support"])
    t.set("min confidence %", input["min_confidence"])
    rules(found, supports, items, input["min_confidence"], board)
