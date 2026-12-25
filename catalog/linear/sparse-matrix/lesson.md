## The idea

Most matrices that come from real problems are **sparse**: nearly all their entries are 0. The
matrix of a road network, of a finite-element mesh or of who-follows-whom has a few nonzero
entries per row and millions of rows. Storing every 0 wastes memory, and multiplying by every
0 wastes time.

**Compressed sparse row** (CSR) stores only the nonzero entries, row after row, in three
arrays:

- `values`: the nonzero entries, all of row 0 first, then all of row 1, and so on;
- `columns`: the column of each of those entries, slot for slot;
- `row start`: where each row's entries begin in the other two arrays. It has one slot more
  than there are rows, and row r's entries are slots `row start[r]` up to, but not including,
  `row start[r+1]`.

On screen the table at the top is the matrix drawn in full, for reference, with blank cells for
zeros. The three bar arrays below it are all that CSR actually stores.

## Why it works

**Building from triples.** Entries often arrive as (row, column, value) triples in no particular
order. **Building from triples in any order: count, add up, place** sorts them by row with a
counting sort, in four passes:

1. Count the entries in each row, keeping the count for row r in `row start[r+1]`.
2. Add up the counts from left to right. Now `row start[r]` is the number of entries in the rows
   above row r: exactly where row r begins.
3. Go through the triples again. Each goes into the slot `row start[r]` of its row, which is then
   moved on by one, so it acts as the row's "next free slot" cursor. Watch the matrix cell light
   up as its entry is placed.
4. Each cursor has now moved to where the next row begins, which is the old value of the next
   slot. Shift them all one place to the right and put 0 in front.

Row 1 of that matrix has no entries, so `row start[1]` and `row start[2]` are both 3: an empty
row starts where it ends.

**Reading a row** is one slice: look up its start and end, and read that stretch of `columns`
and `values`. **Reading a row: one slice of the arrays, empty rows included** reads row 2
(three entries), row 1 (none: the slice is empty) and row 4 (one).

**Matrix times vector**, y = Ax, works row by row: `y[r]` is the sum, over row r's entries,
of the value times `x` at that entry's column. In **Matrix times vector: work only where entries
are**, row 2 has three entries and costs three multiplications; the 20 cells of the matrix
cost 7 multiplications in all, one per stored entry. `sum` shows the row's running total.

## Cost

| Operation | Time |
|---|---|
| Build from nnz triples | O(nnz + rows) |
| Read row r | O(entries in row r) |
| Look up one entry (r, c) | O(entries in row r), or O(log) with sorted columns |
| Matrix times vector | O(nnz + rows) |

Space is two arrays of nnz slots and one of rows + 1, against rows × cols for the dense
matrix. A dense matrix wins only when more than about a third of its entries are nonzero.

## Pitfalls

- **Unsorted columns.** The counting sort keeps the triples of a row in the order they came, so
  in the first input row 0's columns are 4, 0, 2. Multiplying does not care, but looking up an
  entry by binary search, or adding two matrices, needs the columns of each row sorted.
- **Duplicate triples.** Two triples for the same cell become two entries. Most libraries add
  them up when they build the matrix; decide what yours does.
- **Changing the pattern.** Adding a nonzero entry to a CSR matrix means shifting everything after
  it. Build in a format meant for insertion (triples, or a list per row) and convert once.
- **Off by one in `row start`.** It has rows + 1 slots, and the last one is the number of entries.
  Code that loops `for k in range(row_start[r], row_start[r + 1])` relies on that extra slot.

## In practice

CSR is the standard format for sparse linear algebra: iterative solvers such as conjugate
gradient spend nearly all their time in its matrix-vector product, and so does PageRank.
Graphs are stored the same way: `row start` is the adjacency list's offsets, `columns` the
neighbours, and `values` the edge weights.

SciPy has `scipy.sparse.csr_matrix` (and `coo_matrix` for triples, converted with `tocsr()` by
this very counting sort), Eigen has `SparseMatrix` (by columns unless told otherwise), and
Intel MKL, cuSPARSE and PETSc all use CSR. Its mirror image, compressed sparse column (CSC),
stores columns instead and suits algorithms that work column by column.