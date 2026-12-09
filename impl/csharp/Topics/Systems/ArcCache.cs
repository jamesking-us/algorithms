// Adaptive replacement cache (ARC): a cache of c pages split between T1, pages seen once lately,
// and T2, pages seen at least twice. Two ghost lists, B1 and B2, remember the pages recently evicted
// from each. A miss that finds its page in a ghost list shows which side was evicted too soon, and
// moves the target size p of T1 towards that side.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class ArcCache
{
    public enum Outcome { Hit, Ghost, Miss }

    /// <summary>One of ARC's four lists, least recently used first, drawn as a linked list.</summary>
    private sealed class PageList
    {
        private readonly TracedNodes _nodes;
        private readonly TracedNode _label;
        private readonly List<TracedNode> _items = [];

        public PageList(Tracer t, string name)
        {
            _nodes = t.Nodes(name, "list");
            // The first node only carries the list's name; the pages hang off it.
            _label = _nodes.Create(0, name);
            _nodes.Pointer("head", _label);
        }

        public int Count => _items.Count;

        /// <summary>Where the page is in the list, or -1. A cache finds it with a hash table, so this
        /// is not traced.</summary>
        public int Find(int page) => _items.FindIndex(node => node.Peek() == page);

        /// <summary>Add a page at the most recently used end.</summary>
        public void Push(int page)
        {
            TracedNode node = _nodes.Create(page);
            TracedNode last = _items.Count > 0 ? _items[^1] : _label;
            last.SetNext(node);
            _items.Add(node);
        }

        /// <summary>Take out the page at position i (0 is the least recently used) and return it.</summary>
        public int Remove(int i)
        {
            TracedNode node = _items[i];
            _items.RemoveAt(i);
            int page = node.Peek();
            TracedNode before = i > 0 ? _items[i - 1] : _label;
            before.SetNext(node.Next);
            _nodes.Free(node);
            return page;
        }
    }

    private sealed class Arc
    {
        private readonly Tracer _t;
        private readonly int _c;
        private readonly PageList _t1, _t2, _b1, _b2;

        public int P { get; private set; } // the target size of T1
        public int T1Size => _t1.Count;

        public Arc(Tracer t, int capacity)
        {
            _t = t;
            _c = capacity;
            _t1 = new PageList(t, "T1");
            _t2 = new PageList(t, "T2");
            _b1 = new PageList(t, "B1");
            _b2 = new PageList(t, "B2");
            t.Set("p", P);
        }

        /// <summary>Serve one reference. Return Hit, Ghost (a miss remembered by a ghost list) or Miss.</summary>
        public Outcome Request(int page)
        {
            int i = _t1.Find(page);
            if (i >= 0)
            {
                _t1.Remove(i); // seen twice now: it moves to T2
                _t2.Push(page);
                return Outcome.Hit;
            }
            i = _t2.Find(page);
            if (i >= 0)
            {
                _t2.Remove(i);
                _t2.Push(page);
                return Outcome.Hit;
            }

            i = _b1.Find(page);
            if (i >= 0)
            {
                // Evicted from T1 too soon: T1 should be bigger.
                int delta = _b1.Count >= _b2.Count ? 1 : _b2.Count / _b1.Count;
                P = Math.Min(_c, P + delta);
                _t.Set("p", P);
                Replace(false);
                _b1.Remove(i);
                _t2.Push(page);
                return Outcome.Ghost;
            }
            i = _b2.Find(page);
            if (i >= 0)
            {
                // Evicted from T2 too soon: T2 should be bigger, so T1 smaller.
                int delta = _b2.Count >= _b1.Count ? 1 : _b1.Count / _b2.Count;
                P = Math.Max(0, P - delta);
                _t.Set("p", P);
                Replace(true);
                _b2.Remove(i);
                _t2.Push(page);
                return Outcome.Ghost;
            }

            // A page not seen lately. Make room, and keep the ghost lists within their bounds.
            if (_t1.Count + _b1.Count == _c)
            {
                if (_t1.Count < _c)
                {
                    _b1.Remove(0);
                    Replace(false);
                }
                else
                {
                    _t1.Remove(0); // B1 is empty and T1 fills the cache: its oldest page is forgotten
                }
            }
            else
            {
                int total = _t1.Count + _t2.Count + _b1.Count + _b2.Count;
                if (total >= _c)
                {
                    if (total == 2 * _c)
                    {
                        _b2.Remove(0);
                    }
                    Replace(false);
                }
            }
            _t1.Push(page);
            return Outcome.Miss;
        }

        /// <summary>Evict from the cache: from T1 if it is over its target p, otherwise from T2. The
        /// page is remembered at the recent end of the matching ghost list.</summary>
        private void Replace(bool inB2)
        {
            int size = _t1.Count;
            if (size > 0 && (size > P || (inB2 && size == P)))
            {
                _b1.Push(_t1.Remove(0));
            }
            else
            {
                _b2.Push(_t2.Remove(0));
            }
        }
    }

    /// <summary>One reference to a plain LRU cache, least recently used first. Untraced. Return
    /// whether it hit.</summary>
    private static bool LruStep(List<int> recent, int page, int capacity)
    {
        bool hit = recent.Remove(page);
        if (!hit && recent.Count == capacity)
        {
            recent.RemoveAt(0);
        }
        recent.Add(page);
        return hit;
    }

    /// <summary>Serve the references with ARC and with LRU, side by side. Return the hits of each.</summary>
    public static int[] Compare(IReadOnlyList<int> references, int capacity, Tracer t)
    {
        TracedGrid table = t.Table("hits", ["ARC", "LRU"], references.Select(page => page.ToString()).ToList());
        TracedPlot chart = t.Plot("target", ["p", "T1 size"], "reference", "pages");
        var cache = new Arc(t, capacity);
        var recent = new List<int>();
        int[] hits = [0, 0];
        for (int now = 0; now < references.Count; now++)
        {
            int page = references[now];
            Outcome outcome = cache.Request(page);
            table.Set(0, now, page);
            if (outcome == Outcome.Hit)
            {
                hits[0]++;
                t.Set("ARC hits", hits[0]);
                table.Mark(0, now, "target");
            }
            else
            {
                table.Mark(0, now, outcome == Outcome.Ghost ? "pivot" : "frontier");
            }
            table.Set(1, now, page);
            if (LruStep(recent, page, capacity))
            {
                hits[1]++;
                t.Set("LRU hits", hits[1]);
                table.Mark(1, now, "target");
            }
            else
            {
                table.Mark(1, now, "frontier");
            }
            chart.Add("p", now, cache.P);
            chart.Add("T1 size", now, cache.T1Size);
        }
        return hits;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Hit");
        t.Legend("frontier", "Miss");
        t.Legend("pivot", "Ghost hit");
        var references = input.GetProperty("references").EnumerateArray().Select(page => page.GetInt32()).ToList();
        Compare(references, input.GetProperty("capacity").GetInt32(), t);
    }
}
