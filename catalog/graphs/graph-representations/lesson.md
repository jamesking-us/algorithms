## The idea

A graph on paper is dots and lines. A program needs it as data, and there are two standard
ways to store it. The screen shows three views of one graph, built from the same list of
edges:

- the **drawing**, for you;
- the **adjacency matrix**: a table with a row and a column for every node, where
  `matrix[u][v]` is 1 if there is an edge from `u` to `v` and 0 if not;
- the **adjacency lists**: one list per node, holding that node's neighbours. On screen
  they are the row of numbered boxes with the neighbours hanging below each one.

The matrix is filled with zeros first, one cell for every pair of nodes. Then each edge of
the input is recorded in turn: the edge turns green in the drawing, a 1 goes into the
matrix, and an entry is added to a list. An undirected edge is two facts, "`v` is a
neighbour of `u`" and "`u` is a neighbour of `v`", so it is written twice in each structure.

After that the same two questions are put to both structures, and the Variables panel shows
how many cells or entries each one had to read.

## Why it works

Both structures hold exactly the edges and nothing else, so either can answer any question
about the graph. They differ in what is cheap.

**Is there an edge from `u` to `v`?** The matrix reads one cell, `matrix[u][v]`. The lists
have no such shortcut: the only place `v` can be is somewhere in the list of `u`, so that
list is scanned until `v` turns up or the list ends. In **Sparse undirected graph** the
question "edge 3 to 5?" costs one cell or four entries, because 5 happens to be last in the
list of 3. A "no" always costs the whole list.

**Who are the neighbours of `u`?** Now the lists win. The list of `u` is the answer, and
reading it takes one step per neighbour. The matrix has to read the whole row, zeros
included: six cells to find the one neighbour of node 4.

In **Directed graph: the matrix is not symmetric** each edge is written once, in the
direction it points. `matrix[0][2]` is 1 and `matrix[2][0]` is 0, and the matrix is no
longer a mirror image of itself across the diagonal. The list of a node holds only the nodes
its arrows point to.

## Cost

With `V` nodes and `E` edges:

| | Adjacency matrix | Adjacency lists |
|---|---|---|
| Space | O(V²) | O(V + E) |
| Build from an edge list | O(V²) | O(V + E) |
| Is there an edge `u`–`v`? | O(1) | O(degree of `u`) |
| List the neighbours of `u` | O(V) | O(degree of `u`) |
| Visit every edge | O(V²) | O(V + E) |
| Add an edge | O(1) | O(1) |
| Remove an edge | O(1) | O(degree of `u`) |

The row that matters most is "visit every edge". Breadth-first search, depth-first search,
Dijkstra's algorithm and most others spend their time asking for the neighbours of one node
after another. With lists the total is O(V + E); with a matrix it is O(V²) however few edges
there are.

Most real graphs are **sparse**: a road junction joins three or four roads, not a million.
For them the matrix is nearly all zeros, and the lists are far smaller and faster to walk.
**Dense graph: almost every pair joined** shows the other end of the scale. With 9 of the 10
possible edges present, each list is nearly as long as a matrix row, the lists store 18
entries against the matrix's 25 cells, and the matrix answers edge questions in one step.
A matrix cell can also be a single bit, where a list entry is a whole number or a pointer.

## Pitfalls

- **Recording an undirected edge once.** If only `matrix[u][v]` is set, or `v` is only added
  to the list of `u`, the edge exists in one direction and half the graph becomes
  unreachable from the other half.
- **A matrix for a big sparse graph.** A million nodes need 10¹² cells. The lists need a few
  million entries.
- **Scanning lists in a tight loop.** Testing every pair for an edge with lists costs a list
  scan each time. Use a matrix, or keep a hash set of neighbours for each node.
- **"No edge" and "weight 0".** In a weighted matrix a cell holds the weight, and 0 may be a
  valid weight. Use a separate marker for "no edge".
- **Who points at me?** A directed list gives outgoing edges only. The nodes that point to
  `u` are found by scanning every list, unless a second set of lists with the edges reversed
  is kept. In the matrix they are simply column `u`.

## In practice

Adjacency lists are the default, and every other graph topic on this site walks them. Large
static graphs pack all the lists end to end into one array with an index of where each
node's part starts (compressed sparse row), which is kinder to the cache than many small
lists. Matrices are the right choice for small dense graphs, for algorithms that are about
pairs, such as Floyd-Warshall, and wherever a graph is treated as linear algebra: the powers
of the adjacency matrix count walks, and PageRank is repeated multiplication by it. When no
neighbour questions are asked at all, as in Kruskal's and Bellman-Ford's algorithms, the
plain edge list is enough.
