// Apriori: find the sets of items often bought together, one size at a time, and the rules they imply.
//
// The support of an itemset is the number of transactions that contain all of it. Every subset of a frequent
// itemset is frequent too, so the candidates of size k + 1 are built only by joining frequent itemsets of size
// k, and a candidate is dropped without counting if any of its subsets of size k is infrequent. The surviving
// candidates are counted in one pass over the transactions. From each frequent itemset I, a rule A -> I - A
// is reported when its confidence, support(I) / support(A), is high enough.
#include "algoviz/topic.h"

typedef AvInts Itemset;
typedef AV_VEC(Itemset) Itemsets;

static const char *name_of(const Itemset *itemset, const char *const *items) {
  const char *name = "";
  for (int k = 0; k < itemset->len; k++) name = av_format("%s%s", name, items[itemset->items[k]]);
  return name;
}

static bool same_itemset(const Itemset *a, const Itemset *b) {
  if (a->len != b->len) return false;
  for (int k = 0; k < a->len; k++) {
    if (a->items[k] != b->items[k]) return false;
  }
  return true;
}

// The position of the itemset in the list, or -1.
static int find_itemset(const Itemsets *list, const Itemset *itemset) {
  for (int k = 0; k < list->len; k++) {
    if (same_itemset(&list->items[k], itemset)) return k;
  }
  return -1;
}

// Whether a transaction holds every item of the set; stops at the first item missing.
static bool contains(AvGrid *transactions, int row, const Itemset *itemset) {
  for (int k = 0; k < itemset->len; k++) {
    if (av_grid_get(transactions, row, itemset->items[k]) == 0) return false;
  }
  return true;
}

// Join two frequent itemsets of size k that agree on all but their last item into one of size k + 1.
static Itemsets candidates_from(const Itemsets *frequent) {
  Itemsets joined = {0};
  for (int a = 0; a < frequent->len; a++) {
    for (int b = a + 1; b < frequent->len; b++) {
      const Itemset *first = &frequent->items[a];
      const Itemset *second = &frequent->items[b];
      bool agree = true;
      for (int k = 0; k < first->len - 1; k++) {
        if (first->items[k] != second->items[k]) agree = false;
      }
      if (agree) {
        Itemset candidate = av_ints_copy(first);
        av_push(&candidate, av_last(second));
        av_push(&joined, candidate);
      }
    }
  }
  return joined;
}

// The Apriori test: drop one item at a time; every such subset must have been frequent.
static bool has_infrequent_subset(const Itemset *candidate, const Itemsets *frequent) {
  for (int skip = 0; skip < candidate->len; skip++) {
    Itemset subset = {0};
    for (int k = 0; k < candidate->len; k++) {
      if (k != skip) av_push(&subset, candidate->items[k]);
    }
    if (find_itemset(frequent, &subset) < 0) return true;
  }
  return false;
}

typedef struct {
  Itemsets itemsets;
  AvInts supports;
} Found;

// Find every itemset bought together in at least min_support transactions, with its support.
//
// Bucket k - 1 collects the frequent itemsets of size k; the last bucket collects the rejected candidates.
static Found apriori(AvGrid *transactions, AvBuckets *itemsets, AvTracer *t, const char *const *items, int nitems,
                     int min_support) {
  const int rejected = av_buckets_count(itemsets) - 1;
  int key = 0;  // every candidate gets its own key; the bucket shows its label instead
  Found found = {{0}, {0}};
  Itemsets candidates = {0};
  for (int i = 0; i < nitems; i++) {
    Itemset single = {0};
    av_push(&single, i);
    av_push(&candidates, single);
  }
  Itemsets previous = {0};  // the frequent itemsets one item smaller than the candidates
  int size = 1;
  while (candidates.len > 0) {
    av_set(t, "size", av_int(size));
    Itemsets frequent = {0};
    for (int c = 0; c < candidates.len; c++) {
      const Itemset *candidate = &candidates.items[c];
      const char *label = name_of(candidate, items);
      if (size > 1 && has_infrequent_subset(candidate, &previous)) {
        av_buckets_put_label(itemsets, rejected, key, label);  // never counted
        key++;
        continue;
      }
      const int bucket = size - 1;
      av_buckets_put_value_label(itemsets, bucket, key, 0, label);
      const int slot = av_buckets_size(itemsets, bucket) - 1;
      int support = 0;
      for (int row = 0; row < av_grid_rows(transactions); row++) {
        if (contains(transactions, row, candidate)) {
          support++;
          av_buckets_set_value(itemsets, bucket, slot, support);
        }
      }
      if (support >= min_support) {
        av_push(&frequent, *candidate);
        av_push(&found.supports, support);
      } else {
        av_buckets_remove(itemsets, bucket, slot);
        av_buckets_put_value_label(itemsets, rejected, key, support, label);
      }
      key++;
    }
    for (int k = 0; k < frequent.len; k++) av_push(&found.itemsets, frequent.items[k]);
    previous = frequent;
    size++;
    if (size > rejected) break;  // no transaction is longer than this: no bigger itemset can be frequent
    candidates = candidates_from(&frequent);
  }
  return found;
}

// Every rule A -> B with A and B disjoint, A + B frequent and confidence (in whole percent) high enough.
static int rules(const Found *found, const char *const *items, int min_confidence, AvBuckets *board) {
  int count = 0;
  for (int f = 0; f < found->itemsets.len; f++) {
    const Itemset *itemset = &found->itemsets.items[f];
    const int k = itemset->len;
    if (k < 2) continue;
    for (unsigned mask = 1; mask < (1u << k) - 1; mask++) {
      Itemset given = {0};
      Itemset then = {0};
      for (int i = 0; i < k; i++) {
        if (mask & (1u << i)) {
          av_push(&given, itemset->items[i]);
        } else {
          av_push(&then, itemset->items[i]);
        }
      }
      const int at = find_itemset(&found->itemsets, &given);
      const int confidence = found->supports.items[f] * 100 / found->supports.items[at];
      if (confidence >= min_confidence) {
        av_buckets_put_value_label(board, 0, count, confidence,
                                   av_format("%s->%s", name_of(&given, items), name_of(&then, items)));
        count++;
      }
    }
  }
  return count;
}

static void run(const AvJson *input, AvTracer *t) {
  const int nitems = av_len(av_get(input, "items"));
  const char **items = av_as_strs(av_get(input, "items"));
  const AvJson *baskets = av_get(input, "transactions");
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  const char **rows = AV_NEW(const char *, av_len(baskets));
  int longest = 1;
  for (int r = 0; r < av_len(baskets); r++) {
    const AvJson *basket = av_at(baskets, r);
    AvJson *row = av_json_push(values, av_json(av_json_array()));
    for (int i = 0; i < nitems; i++) {
      bool bought = false;
      for (int b = 0; b < av_len(basket); b++) bought = bought || strcmp(av_at_str(basket, b), items[i]) == 0;
      av_json_push(row, bought ? av_int(1) : av_null());
    }
    rows[r] = av_format("T%d", r + 1);
    if (av_len(basket) > longest) longest = av_len(basket);
  }
  av_json_put(spec, "row_labels", av_str_list(rows, av_len(baskets)));
  av_json_put(spec, "col_labels", av_str_list(items, nitems));
  AvGrid *transactions = av_grid(t, "transactions", spec);
  const char **labels = AV_NEW(const char *, longest + 1);
  for (int k = 1; k <= longest; k++) labels[k - 1] = av_format("size %d", k);
  labels[longest] = "rejected";
  AvBuckets *itemsets = av_labelled_buckets(t, "itemsets", longest + 1, labels);
  AvBuckets *board = av_labelled_buckets(t, "rules", 1, ((const char *[]){"confidence %"}));
  const int min_support = (int)av_get_int(input, "min_support");
  av_set(t, "min support", av_int(min_support));
  const Found found = apriori(transactions, itemsets, t, items, nitems, min_support);
  const int min_confidence = (int)av_get_int(input, "min_confidence");
  av_set(t, "min confidence %", av_int(min_confidence));
  rules(&found, items, min_confidence, board);
}

ALGOVIZ_TOPIC("machine-learning/apriori", run);
