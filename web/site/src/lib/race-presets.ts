// Races worth watching. The contestants are listed in the order they finish, and
// web/site/test/race-presets.test.ts runs every race to hold them, and what is said of them, to that.

export interface RacePreset {
  title: string;
  /** What to look for. It must be true of this very race. */
  look: string;
  group: string;
  /** Topics in the order they finish. */
  who: string[];
  shape: string;
  size: number;
  seed: number;
}

const race = (title: string, look: string, group: string, who: string, shape: string, size: number, seed = 1): RacePreset => {
  const modules: Record<string, string> = { sorting: 'sorting', searching: 'searching', 'search-trees': 'trees', matching: 'strings' };
  return { title, look, group, who: who.split(' ').map((name) => `${modules[group]}/${name}`), shape, size, seed };
};

export const PRESETS: RacePreset[] = [
  race(
    'Sixteen values: merge sort comes last',
    'Merge sort is the better algorithm on paper, but on sixteen values it finishes behind bubble sort: it copies every value out and back at every level.',
    'sorting', 'quicksort insertion-sort bubble-sort merge-sort', 'random', 16,
  ),
  race(
    'Forty-eight values: n² begins to show',
    'The same four sorts on three times as many values. Now bubble sort comes last. Insertion sort is still ahead of merge sort, and quicksort needs less than half the work of either.',
    'sorting', 'quicksort insertion-sort merge-sort bubble-sort', 'random', 48,
  ),
  race(
    'Quicksort at its worst: values already in order',
    'The usual winner comes last. The pivot is the last value, which here is always the largest, so each pass takes one value off the end. Insertion sort looks at each value once and is done.',
    'sorting', 'insertion-sort heapsort merge-sort quicksort', 'sorted', 32,
  ),
  race(
    'One value out of place',
    'Everything is in order but the smallest value, which is last. Bubble sort moves it one place in each pass. Cocktail shaker sort goes back the other way and takes it home in one.',
    'sorting', 'insertion-sort cocktail-shaker-sort comb-sort bubble-sort', 'smallest-last', 32,
  ),
  race(
    'Back to front',
    'Every pair of neighbours is in the wrong order. Shellsort carries values a long way in one move; insertion sort and gnome sort carry them step by step, and gnome sort walks back over each trip as well.',
    'sorting', 'shellsort heapsort insertion-sort gnome-sort', 'reversed', 24,
  ),
  race(
    'Only four different values',
    'Three-way quicksort puts all the values equal to the pivot in place at once, and so has far less left to do than plain quicksort.',
    'sorting', 'three-way-quicksort quicksort heapsort merge-sort', 'few-distinct', 32,
  ),
  race(
    'Linear time is not always less time',
    'Counting sort and radix sort take time in proportion to n, and still lose to two sorts that do not: on 32 values the passes over their tables cost more than all of quicksort\'s comparisons.',
    'sorting', 'quicksort heapsort counting-sort radix-sort', 'random', 32,
  ),
  race(
    'Up, then down: Timsort looks first',
    'The values rise and then fall. Timsort looks for runs that are there already and merges those. Merge sort splits everything down to single values without looking.',
    'sorting', 'timsort introsort quicksort merge-sort', 'organ-pipe', 48,
  ),
  race(
    'Linear search beats binary search',
    'The key looked for is the second of 32. Linear search meets it on its second look, while binary search starts in the middle and halves its way down.',
    'searching', 'linear-search exponential-search binary-search interpolation-search', 'bunched-present', 32,
  ),
  race(
    'Interpolation search guesses badly',
    'The keys are crowded at the low end. Interpolation search works out where the key should be if they were evenly spread, guesses too low again and again, and takes five looks at the keys for each one of binary search.',
    'searching', 'binary-search exponential-search interpolation-search linear-search', 'bunched-present', 48,
  ),
  race(
    'Keys that arrive in order',
    'The plain search tree grows into a list, and each new key walks down all of it. The splay tree, which promises least about its shape, wins: the last key is always at the root, so the next goes in beside it.',
    'search-trees', 'splay-tree treap red-black-tree binary-search-tree', 'sorted', 16,
  ),
  race(
    'Keys that arrive in random order',
    'The same trees when chance has shuffled the keys. The plain search tree is nearly as good as those that work to stay balanced, and the splay tree falls to last.',
    'search-trees', 'red-black-tree avl-tree binary-search-tree splay-tree', 'random', 32,
  ),
  race(
    'Preparation that never pays',
    'The text has none of the letters of the pattern. Naive matching gives up on its first comparison at every place, and wins: the others spend more on their tables than they save.',
    'matching', 'naive-pattern-matching boyer-moore-horspool knuth-morris-pratt boyer-moore', 'strangers', 48,
  ),
  race(
    'Naive matching at its worst',
    'All As, and a pattern that differs only in its last letter. Naive matching reads the whole pattern at every place before it finds out. Rabin-Karp compares one number instead.',
    'matching', 'rabin-karp boyer-moore-horspool knuth-morris-pratt naive-pattern-matching', 'last-differs', 48,
  ),
  race(
    'Boyer-Moore-Horspool at its worst',
    'Now the pattern differs in its first letter. Horspool compares from the right, so it meets that letter last, and then slides by a single place. Naive matching meets it first and wins.',
    'matching', 'naive-pattern-matching knuth-morris-pratt boyer-moore boyer-moore-horspool', 'first-differs', 32,
  ),
  race(
    'The pattern is everywhere',
    'Text and pattern are all As. Knuth-Morris-Pratt keeps what it has matched and reads each letter of the text once. The others compare the whole pattern at every place.',
    'matching', 'knuth-morris-pratt naive-pattern-matching rabin-karp boyer-moore', 'all-same', 32,
  ),
];
