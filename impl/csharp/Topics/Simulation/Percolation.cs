// Percolation: open the sites of an n-by-n grid in random order until open sites join the top to the bottom.
//
// Union-find keeps track of which open sites are connected. Two extra elements, a virtual top
// joined to every open site in the first row and a virtual bottom joined to every open site in the
// last, turn "does any top site connect to any bottom site?" into one question: are the virtual
// top and the virtual bottom in the same set?
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class Percolation
{
    /// <summary>Disjoint sets over 0..count-1, with union by size and path compression.</summary>
    private sealed class UnionFind
    {
        private readonly int[] _parent;
        private readonly int[] _size;

        public UnionFind(int count)
        {
            _parent = Enumerable.Range(0, count).ToArray();
            _size = Enumerable.Repeat(1, count).ToArray();
        }

        public int Find(int x)
        {
            int root = x;
            while (_parent[root] != root)
            {
                root = _parent[root];
            }
            while (x != root) // path compression: point every node passed straight at the root
            {
                int above = _parent[x];
                _parent[x] = root;
                x = above;
            }
            return root;
        }

        public void Union(int a, int b)
        {
            int rootA = Find(a), rootB = Find(b);
            if (rootA == rootB)
            {
                return;
            }
            if (_size[rootA] > _size[rootB])
            {
                (rootA, rootB) = (rootB, rootA);
            }
            _parent[rootA] = rootB; // the smaller tree goes under the larger
            _size[rootB] += _size[rootA];
        }
    }

    /// <summary>The sites above, right of, below and left of this one.</summary>
    private static List<int> Neighbours(int site, int n)
    {
        int r = site / n, c = site % n;
        (int Row, int Col)[] steps = [(r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)];
        return steps.Where(s => 0 <= s.Row && s.Row < n && 0 <= s.Col && s.Col < n).Select(s => s.Row * n + s.Col).ToList();
    }

    /// <summary>Water reaches <paramref name="site"/>: let it run on into every open site joined to it that is not yet full.</summary>
    private static void Fill(TracedGrid grid, int n, bool[] isOpen, bool[] full, int site)
    {
        var stack = new Stack<int>();
        stack.Push(site);
        full[site] = true;
        while (stack.Count > 0)
        {
            int here = stack.Pop();
            grid.Mark(here / n + 1, here % n, "visited");
            foreach (int other in Neighbours(here, n))
            {
                if (isOpen[other] && !full[other])
                {
                    full[other] = true;
                    stack.Push(other);
                }
            }
        }
    }

    /// <summary>
    /// Open sites in the given order until the system percolates. Returns how many were opened.
    /// Site s is row s / n and column s % n of the n-by-n system, drawn one row lower on the grid:
    /// the grid's first and last rows are the virtual top and bottom.
    /// </summary>
    public static int Percolate(TracedGrid grid, Tracer t, int n, List<int> order)
    {
        int top = n * n, bottom = n * n + 1;
        var sets = new UnionFind(n * n + 2);
        var isOpen = new bool[n * n];
        var full = new bool[n * n];
        for (int c = 0; c < n; c++)
        {
            grid.Mark(0, c, "visited");
            grid.Mark(n + 1, c, "target");
        }
        int opened = 0;
        foreach (int site in order)
        {
            isOpen[site] = true;
            opened++;
            grid.Mark(site / n + 1, site % n, "frontier");
            t.Set("open sites", opened);
            if (site < n)
            {
                sets.Union(site, top);
            }
            if (site >= n * (n - 1))
            {
                sets.Union(site, bottom);
            }
            foreach (int other in Neighbours(site, n))
            {
                if (isOpen[other])
                {
                    sets.Union(site, other);
                }
            }
            if (sets.Find(site) == sets.Find(top))
            {
                Fill(grid, n, isOpen, full, site);
            }
            if (sets.Find(top) == sets.Find(bottom))
            {
                for (int c = 0; c < n; c++)
                {
                    grid.Mark(n + 1, c, "visited");
                }
                t.Set("fraction open", (double)opened / (n * n));
                t.Note($"The virtual top and bottom are in one set: the system percolates with {opened} of {n * n} sites open.");
                return opened;
            }
        }
        return opened;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid grid = t.Grid("sites", input.GetProperty("grid"));
        int n = grid.Cols;
        var order = Enumerable.Range(0, n * n).ToList();
        new Prng(input.GetProperty("seed").GetUInt64()).Shuffle(order);
        Percolate(grid, t, n, order);
    }
}
