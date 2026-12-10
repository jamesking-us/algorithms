## The idea

**Apriori** finds the sets of items that are often bought together, and the rules they imply,
such as "people who buy jam also buy milk". The **support** of an itemset is the number of
transactions (baskets) that contain all of its items. An itemset is **frequent** when its
support reaches the minimum support. Apriori finds the frequent itemsets one size at a time:

1. Count every single item; keep the frequent ones.
2. Build the candidates of size k + 1 by joining two frequent itemsets of size k that agree on
   all but their last item.
3. Drop a candidate without counting it if any of its subsets of size k is not frequent.
4. Count the remaining candidates in one pass over the transactions and keep the frequent ones.
   Stop when no candidates are left.

Then every frequent itemset I is split in every way into A → I − A. The **confidence** of the
rule is support(I) / support(A), the share of the baskets holding A that also hold the rest. A
rule is kept when its confidence reaches the minimum confidence.

The examples use eight shopping baskets over five items, written as one-letter codes: M for
milk, B for bread, E for eggs, J for jam and T for tea. An itemset is written as its codes side
by side, so MBJ is milk, bread and jam.

On screen the transactions table has a row per basket and a column per item. Each candidate
appears in the bucket of its size with a count of 0, and the count rises as the matching
baskets are found; the cells read while checking a basket light up. A candidate that ends below
the minimum support moves to the **rejected** bucket with its final count. A candidate pruned by
step 3 goes to **rejected** with no count at all: it was never counted. The rules then fill
the second panel, each with its confidence in percent (rounded down).

## Why it works

The whole algorithm rests on one fact: if an itemset is frequent, so is every subset of it,
because every basket that holds the set holds each subset. Turned round, a set with an
infrequent subset cannot be frequent, so it need not be counted. The join in step 2 builds
each candidate exactly once (from its two subsets that differ only in the last item), and
step 3 checks the others.

**Eight baskets, support 3: pairs, one triple and their rules.** Milk and bread are in 6
baskets each, eggs and jam in 4, tea in only 2, so T is rejected and never appears again: no
pair with tea is even built. Of the six pairs of the other four items, ME (2) and EJ (1) fall
short. The frequent pairs give two candidate triples: MBJ is counted and has support 3, while
BEJ is dropped uncounted because EJ is not frequent. Seven rules reach 70% confidence, among
them J → M (all 4 baskets with jam hold milk, 100%), E → B (100%) and J → MB (3 of 4, 75%).
The reverse of the first, M → J, has only 4 of 6, so it is not reported: confidence is not
symmetric.

**Support 2: more survive, and the Apriori test prunes uncounted.** With a lower bar, T
(support 2) survives the first level, so four pairs with tea are built and counted, and all
fall short. Two triples are frequent (MBE with 2, MBJ with 3), and three candidates are
pruned without counting: MEJ and BEJ (both contain the infrequent EJ) and the one candidate
of size 4, MBEJ. One more rule appears, ME → B at 100%.

**Support 5: only two items are frequent, and no rule survives.** Only M and B reach 5.
Their pair MB is counted, has support 4 and is rejected, so there is no frequent itemset with
two items and therefore no rule. The first level alone removed three of the five items.

## Cost

| Step | Cost |
|---|---|
| Counting one level | O(candidates · transactions · k) |
| Generating candidates | O(frequent² · k) per level |
| Rules from one itemset of size k | O(2^k) splits |

With m items there can be up to 2^m itemsets, and that is the real worst case: if many
items are always bought together every subset of them is frequent. In practice support
thresholds keep the levels small, and the time goes into the passes over the data, one per
level.

## Pitfalls

- **Threshold too low.** The number of frequent itemsets can explode; a few very common items
  make almost every combination frequent. **Threshold too high** finds only what everyone
  already knows, as in the third input.
- **Confidence misleads on common items.** A rule A → B can have high confidence just because
  B is in almost every basket. *Lift*, confidence divided by the share of baskets holding B,
  compares with that baseline: a lift near 1 means A tells nothing about B.
- **A rule is not a cause.** Baskets holding jam also hold milk, but putting jam on offer need
  not sell more milk.
- **Many passes over the data.** Each level reads the whole database once, which is slow when
  it does not fit in memory.

## In practice

Agrawal and Srikant published Apriori in 1994 for market-basket analysis of supermarket
transactions; it is the classic algorithm of association-rule mining. FP-growth (2000) avoids
generating candidates by compressing the transactions into a prefix tree and is usually much
faster; Eclat counts with lists of transaction ids instead. The same frequent-itemset idea is
used for product recommendations, web usage mining, finding co-occurring symptoms or
prescriptions in medical records, and in libraries such as mlxtend and Spark MLlib.
