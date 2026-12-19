//! Apriori: find the sets of items often bought together, one size at a time, and the rules they imply.
//!
//! The support of an itemset is the number of transactions that contain all of it. Every subset of a frequent
//! itemset is frequent too, so the candidates of size k + 1 are built only by joining frequent itemsets of size
//! k, and a candidate is dropped without counting if any of its subsets of size k is infrequent. The surviving
//! candidates are counted in one pass over the transactions. From each frequent itemset I, a rule A -> I - A
//! is reported when its confidence, support(I) / support(A), is high enough.

use algoviz::prelude::*;

type Itemset = Vec<usize>;

fn name_of(itemset: &Itemset, items: &[String]) -> String {
    let mut name = String::new();
    for &item in itemset {
        name += &items[item];
    }
    name
}

/// Whether a transaction holds every item of the set; stops at the first item missing.
fn contains(transactions: &TracedGrid, row: usize, itemset: &Itemset) -> bool {
    for &item in itemset {
        if transactions.get(row, item) == 0 {
            return false;
        }
    }
    true
}

/// Join two frequent itemsets of size k that agree on all but their last item into one of size k + 1.
fn candidates_from(frequent: &[Itemset]) -> Vec<Itemset> {
    let mut joined = Vec::new();
    for a in 0..frequent.len() {
        for b in a + 1..frequent.len() {
            let k = frequent[a].len() - 1;
            if frequent[a][..k] == frequent[b][..k] {
                let mut candidate = frequent[a].clone();
                candidate.push(frequent[b][frequent[b].len() - 1]);
                joined.push(candidate);
            }
        }
    }
    joined
}

/// The Apriori test: drop one item at a time; every such subset must have been frequent.
fn has_infrequent_subset(candidate: &Itemset, frequent: &[Itemset]) -> bool {
    for skip in 0..candidate.len() {
        let mut subset = Vec::new();
        for (k, &item) in candidate.iter().enumerate() {
            if k != skip {
                subset.push(item);
            }
        }
        if !frequent.contains(&subset) {
            return true;
        }
    }
    false
}

#[derive(Default)]
struct Found {
    itemsets: Vec<Itemset>,
    supports: Vec<i64>,
}

/// Find every itemset bought together in at least min_support transactions, with its support.
///
/// Bucket k - 1 collects the frequent itemsets of size k; the last bucket collects the rejected candidates.
fn apriori(
    transactions: &TracedGrid,
    itemsets: &mut TracedBuckets,
    t: &Tracer,
    items: &[String],
    min_support: i64,
) -> Found {
    let rejected = itemsets.count() - 1;
    let mut key = 0; // every candidate gets its own key; the bucket shows its label instead
    let mut found = Found::default();
    let mut candidates: Vec<Itemset> = (0..items.len()).map(|i| vec![i]).collect();
    let mut previous: Vec<Itemset> = Vec::new(); // the frequent itemsets one item smaller than the candidates
    let mut size = 1;
    while !candidates.is_empty() {
        t.set("size", size);
        let mut frequent = Vec::new();
        for candidate in &candidates {
            let label = name_of(candidate, items);
            if size > 1 && has_infrequent_subset(candidate, &previous) {
                itemsets.put_labelled(rejected, key, &label); // never counted
                key += 1;
                continue;
            }
            let bucket = size - 1;
            itemsets.put_value_labelled(bucket, key, 0, &label);
            let slot = itemsets.size(bucket) - 1;
            let mut support = 0;
            for row in 0..transactions.rows() {
                if contains(transactions, row, candidate) {
                    support += 1;
                    itemsets.set_value(bucket, slot, support);
                }
            }
            if support >= min_support {
                frequent.push(candidate.clone());
                found.supports.push(support);
            } else {
                itemsets.remove(bucket, slot);
                itemsets.put_value_labelled(rejected, key, support, &label);
            }
            key += 1;
        }
        found.itemsets.extend(frequent.iter().cloned());
        size += 1;
        if size > rejected {
            break; // no transaction is longer than this: no bigger itemset can be frequent
        }
        candidates = candidates_from(&frequent);
        previous = frequent;
    }
    found
}

/// Every rule A -> B with A and B disjoint, A + B frequent and confidence (in whole percent) high enough.
fn rules(found: &Found, items: &[String], min_confidence: i64, board: &mut TracedBuckets) -> i64 {
    let mut count = 0;
    for (f, itemset) in found.itemsets.iter().enumerate() {
        let k = itemset.len();
        if k < 2 {
            continue;
        }
        for mask in 1u32..(1u32 << k) - 1 {
            let mut given = Vec::new();
            let mut then = Vec::new();
            for (i, &item) in itemset.iter().enumerate() {
                if mask & (1u32 << i) != 0 {
                    given.push(item);
                } else {
                    then.push(item);
                }
            }
            let at = found.itemsets.iter().position(|s| *s == given).unwrap();
            let confidence = found.supports[f] * 100 / found.supports[at];
            if confidence >= min_confidence {
                board.put_value_labelled(
                    0,
                    count,
                    confidence,
                    &format!("{}->{}", name_of(&given, items), name_of(&then, items)),
                );
                count += 1;
            }
        }
    }
    count
}

pub fn run(input: &Json, t: &Tracer) {
    let items = input["items"].as_string_vec();
    let baskets = input["transactions"].as_array();
    let mut values = Vec::new();
    let mut rows: Vec<String> = Vec::new();
    let mut longest = 1;
    for basket in baskets {
        let mut row = Vec::new();
        for item in &items {
            let mut bought = false;
            for b in basket.as_array() {
                bought = bought || b.as_str() == item;
            }
            row.push(if bought { Json::from(1) } else { Json::Null });
        }
        values.push(Json::Array(row));
        rows.push(format!("T{}", rows.len() + 1));
        longest = longest.max(basket.len());
    }
    let transactions = t.grid(
        "transactions",
        &Json::object(vec![
            ("values", Json::Array(values)),
            ("row_labels", Json::from(rows)),
            ("col_labels", Json::from(&items)),
        ]),
    );
    let mut labels: Vec<String> = (1..=longest).map(|k| format!("size {k}")).collect();
    labels.push("rejected".to_string());
    let mut itemsets = t.labelled_buckets("itemsets", labels.len(), &labels);
    let mut board = t.labelled_buckets("rules", 1, &["confidence %"]);
    let min_support = input["min_support"].as_i64();
    t.set("min support", min_support);
    let found = apriori(&transactions, &mut itemsets, t, &items, min_support);
    let min_confidence = input["min_confidence"].as_i64();
    t.set("min confidence %", min_confidence);
    rules(&found, &items, min_confidence, &mut board);
}
