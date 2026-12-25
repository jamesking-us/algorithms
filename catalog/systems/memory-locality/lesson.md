## The idea

Adding up n values takes n steps from an array and n steps from a linked list. Both are O(n). On a real
machine the array is usually faster, often by a lot, and the reason is not in the count of steps. It is
in where the values are.

Memory is not fetched word by word. When the processor needs a word it does not have, a whole **line**
of neighbouring words comes in and stays for a while in a small, fast **cache**. If the next word needed
is in the same line, it is already there: a **hit**. If not, that is a **miss**, and a slow trip to
memory.

The `memory` table has one row per line, labelled with the addresses in it. The array is at the top,
from address 0. Below it are the nodes of a linked list holding the same values. A node is two words
side by side: a value, and the address of the next node, shown as an arrow and a number. To follow
`→122`, find the row whose addresses include 122. An empty cell belongs to something else, and lines that
hold none of our data are left out, so two rows next to each other may be far apart in memory.

Both walks read through the same small cache, which starts empty each time. A word that missed and a
word that hit are coloured differently, and so is a word that **came with the line** but has not been
read. The `cache` table shows which lines are held and when each was last used. The chart draws the
misses of each walk against the elements visited.

## Why it works

The array's address rule is start + i, so the next element is always the next word. One miss brings in
a line of B words and the B - 1 reads that follow are hits. The whole walk misses about n / B times.

A list makes no promise about where the next node is. It only says where, and only once the node has been
read. So the worst case is a miss at every node.

- **scattered**: 8 nodes in 8 different lines. The array misses 2 times, the list 8 times. The list's hits
  are all on the second word of a node, which came in with the first. The other two words of each line
  were fetched for nothing.
- **in-order**: the same list with its nodes placed one after another. Two nodes fit in a line, so the
  list misses 4 times. The harm was in the layout, not in the name of the structure. It still misses twice
  as often as the array, because half of what it fetches is addresses.
- **longer-line**: the scattered nodes again, with 8 words to a line. The array now misses once. The list
  still misses 8 times: a longer line only brings in more words that it does not want.
- **bigger-nodes**: the nodes are in order, but each is 4 words long, two of which the walk never reads.
  One node fills a line, so there are 8 misses, as many as when the nodes were scattered.

## Cost

Let n be the number of values, B the words in a line and w the words in a node.

| Layout | Reads | Misses |
|---|---|---|
| Array | n | about n / B |
| List, nodes in order | 2n | about n × w / B, when w is at most B |
| List, nodes scattered | 2n | up to n, if each node lies within one line |

All of these are O(n). Big O notation drops constant factors, and B is a constant factor. A node that
straddles two lines can cost two misses.

## Pitfalls

- **This is a model.** It has 4 lines of 4 or 8 words, counts misses and knows nothing about time. Real
  caches are far larger and come in several levels. A list that fits in the cache and was used recently
  can be walked with no misses at all, wherever its nodes are.
- **The miss count leaves out prefetching.** Many processors notice a steady run through memory and fetch
  the next lines before they are asked for. That suits an array. A scattered list gives no pattern to
  notice, and the address of the next node is unknown until the present one has arrived. So the array can
  win by more than the misses here suggest.
- **A new list can look fine.** Many allocators place objects made one after another close together, as in
  **in-order**. After a long time of inserting, removing and sorting, the order of the links and the order
  in memory drift apart, as in **scattered**. A test on a freshly built list does not show this.
- **The scattered addresses are an example.** They were chosen so that no two nodes share a line. In
  another scatter, two nodes might share one by luck, and the list would save a miss.
- **An array of pointers is not an array of values.** If the elements are references to separate objects,
  the references are side by side but the objects may be scattered, and reading them misses like a list.

## In practice

- **Use a dynamic array by default.** It is the usual choice for a sequence that is mostly read or grown
  at the end.
- **A linked list still has its place**: when you already hold a node and must insert or remove there
  without moving the others, or when addresses must not change. Finding the place by walking is the part
  that misses.
- **Unrolled lists** keep several values in each node, so a miss brings in several useful values.
- **B-trees** apply the same thought to search trees: a wide node holds many keys side by side, so each
  fetch answers more than one comparison.
- **Arena allocation** takes nodes from one large block, one after another, which keeps nodes made
  together close together.
- **Keep apart what is read apart.** If a loop needs one field of a large record, an array of that field
  alone wastes less of each line. **bigger-nodes** shows the cost of the other choice.

**CPU cache simulator** looks inside the cache itself: how lines are placed, and the kinds of miss.
