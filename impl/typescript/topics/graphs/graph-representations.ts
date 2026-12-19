// Graph representations: one edge list stored as an adjacency matrix and as adjacency lists.
import type { GraphSpec, TracedBuckets, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/** One row and one column per node: matrix[u][v] is 1 when there is an edge from u to v. */
function buildMatrix(g: TracedGraph, t: Tracer): TracedGrid {
  const n = g.size();
  const labels = Array.from({ length: n }, (_, u) => g.label(u));
  const matrix = t.table('matrix', labels, labels);
  for (let u = 0; u < n; u++) {
    for (let v = 0; v < n; v++) {
      matrix.set(u, v, 0); // every pair of nodes gets a cell, edge or no edge
    }
  }
  return matrix;
}

/** One list per node, empty to begin with: lists[u] will hold the neighbours of u. */
function buildLists(g: TracedGraph, t: Tracer): TracedBuckets {
  return t.buckets('lists', g.size());
}

/** Record the edge from u to v in both structures. An undirected edge is recorded both ways. */
function addEdge(matrix: TracedGrid, lists: TracedBuckets, u: number, v: number, directed: boolean): void {
  matrix.set(u, v, 1);
  lists.put(u, v);
  if (!directed) {
    matrix.set(v, u, 1);
    lists.put(v, u);
  }
}

/** Is there an edge from u to v? One cell answers it. */
function matrixHasEdge(matrix: TracedGrid, u: number, v: number): boolean {
  return matrix.get(u, v) === 1;
}

/** Where v is in the list of u, or -1 if there is no edge from u to v. Scans the list. */
function listPosition(lists: TracedBuckets, u: number, v: number): number {
  lists.probe(u);
  for (let i = 0; i < lists.size(u); i++) {
    if (lists.key(u, i) === v) {
      return i;
    }
  }
  return -1;
}

/** The neighbours of u: every column of row u has to be read. */
function matrixNeighbours(matrix: TracedGrid, u: number): number[] {
  const neighbours: number[] = [];
  for (let v = 0; v < matrix.cols(); v++) {
    if (matrix.get(u, v) === 1) {
      neighbours.push(v);
    }
  }
  return neighbours;
}

/** The neighbours of u: its list is the answer. */
function listNeighbours(lists: TracedBuckets, u: number): number[] {
  lists.probe(u);
  const neighbours: number[] = [];
  for (let i = 0; i < lists.size(u); i++) {
    neighbours.push(lists.key(u, i));
  }
  return neighbours;
}

/** The labels of some nodes as one piece of text, for display. */
function names(g: TracedGraph, nodes: number[]): string {
  return nodes.length > 0 ? nodes.map((v) => g.label(v)).join(' ') : 'none';
}

/** Answer "is there an edge from u to v?" with each structure and show what each one read. */
function askEdge(g: TracedGraph, matrix: TracedGrid, lists: TracedBuckets, t: Tracer, u: number, v: number): boolean {
  t.set('question', `edge ${g.label(u)} to ${g.label(v)}?`);
  g.markNode(u, 'active');
  g.markNode(v, 'target');
  const found = matrixHasEdge(matrix, u, v);
  t.set('matrix cells read', 1);
  const position = listPosition(lists, u, v);
  t.set('list entries read', position !== -1 ? position + 1 : lists.size(u));
  t.set('answer', found ? 'yes' : 'no');
  g.markNode(u, 'idle');
  g.markNode(v, 'idle');
  return found;
}

/** Answer "who are the neighbours of u?" with each structure and show what each one read. */
function askNeighbours(g: TracedGraph, matrix: TracedGrid, lists: TracedBuckets, t: Tracer, u: number): number[] {
  t.set('question', `neighbours of ${g.label(u)}?`);
  g.markNode(u, 'active');
  const fromMatrix = matrixNeighbours(matrix, u);
  t.set('matrix cells read', matrix.cols());
  const fromLists = listNeighbours(lists, u);
  t.set('list entries read', fromLists.length);
  for (const v of fromLists) {
    g.markNode(v, 'frontier');
  }
  t.set('answer', names(g, fromLists));
  for (const v of fromLists) {
    g.markNode(v, 'idle');
  }
  g.markNode(u, 'idle');
  return fromMatrix;
}

interface Input {
  graph: GraphSpec;
  edge_queries: [number, number][];
  neighbour_queries: number[];
}

export function run(input: Input, t: Tracer): void {
  const g = t.graph('g', input.graph);
  const matrix = buildMatrix(g, t);
  const lists = buildLists(g, t);
  for (const { u, v } of g.edges()) {
    g.markEdge(u, v, 'done');
    addEdge(matrix, lists, u, v, g.directed);
  }
  for (const [u, v] of input.edge_queries) {
    askEdge(g, matrix, lists, t, u, v);
  }
  for (const u of input.neighbour_queries) {
    askNeighbours(g, matrix, lists, t, u);
  }
}
