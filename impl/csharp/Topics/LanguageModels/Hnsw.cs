// HNSW: an index for approximate nearest-neighbour search. Every point is linked to a few near
// neighbours in layer 0, and a random few points are also linked in sparser layers above. A search
// hops greedily through the upper layers, then explores layer 0 with a small beam.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

/// <summary>
/// A hierarchical navigable small world graph over points in the plane.
/// A point has at most <c>m</c> links in each upper layer and 2 x m in layer 0. Links go both ways.
/// </summary>
public sealed class Hnsw
{
    private const string Names = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    private readonly Tracer _t;
    private readonly int _m;
    private readonly int _efConstruction;
    private readonly Prng _prng;
    private readonly List<TracedPlane> _planes = [];
    private readonly List<double> _xs = [];
    private readonly List<double> _ys = [];
    private readonly List<List<List<int>>> _links = []; // _links[layer][p]: p's neighbours there
    private readonly List<List<int>> _dot = []; // _dot[layer][p]: p's number on that layer's plane
    private int _top = -1; // the top layer in use
    private double[] _far = []; // squared distance from the query of the search in progress, or -1
    private readonly int[] _marker; // the query's dot on each plane

    public Hnsw(Tracer t, int extent, int layers, int m, int efConstruction, Prng prng)
    {
        (_t, _m, _efConstruction, _prng) = (t, m, efConstruction, prng);
        // One plane for each layer, the top layer first. Each is the square from 0 to `extent`.
        for (int layer = layers - 1; layer >= 0; layer--)
        {
            JsonElement spec = JsonSerializer.SerializeToElement(
                new { x_min = 0, x_max = extent, y_min = 0, y_max = extent, x_label = $"layer {layer}" });
            _planes.Insert(0, t.Plane($"layer {layer}", spec));
        }
        for (int layer = 0; layer < layers; layer++)
        {
            _links.Add([]);
            _dot.Add([]);
        }
        _marker = Enumerable.Repeat(-1, layers).ToArray();
    }

    public int Count => _xs.Count;

    /// <summary>Where every search starts: a point of the top layer in use.</summary>
    public int Entry { get; private set; } = -1;

    public int Measured { get; private set; }

    // -- distances -----------------------------------------------------------------

    /// <summary>The squared distance between two points of the index.</summary>
    private double Between(int a, int b)
    {
        double dx = _xs[a] - _xs[b];
        double dy = _ys[a] - _ys[b];
        return dx * dx + dy * dy;
    }

    /// <summary>Work out how far point p is from the query, unless this search has done so already.</summary>
    private void Measure(int p, double qx, double qy, int layer)
    {
        if (_far[p] >= 0.0)
        {
            return;
        }
        double dx = _xs[p] - qx;
        double dy = _ys[p] - qy;
        _far[p] = dx * dx + dy * dy;
        Measured++;
        _planes[layer].Pair(_marker[layer], _dot[layer][p]);
        _t.Set("distances measured", Measured);
    }

    /// <summary>Is a nearer the query than b? Of two equally near, the one added first counts as nearer.</summary>
    private bool Nearer(int a, int b) => _far[a] < _far[b] || (_far[a] == _far[b] && a < b);

    /// <summary>Insert p into a list kept nearest first.</summary>
    private void PutInOrder(List<int> items, int p)
    {
        int place = items.Count;
        while (place > 0 && Nearer(p, items[place - 1]))
        {
            place--;
        }
        items.Insert(place, p);
    }

    // -- searching one layer -------------------------------------------------------

    /// <summary>
    /// The up to <paramref name="ef"/> nearest points to the query that a walk from <paramref name="entries"/>
    /// finds in one layer, nearest first.
    /// <c>beam</c> holds the best found so far and <c>candidates</c> the points whose links are still to
    /// be followed. With ef = 1 this is a greedy walk: move to a nearer neighbour until there is none.
    /// </summary>
    private List<int> SearchLayer(double qx, double qy, List<int> entries, int ef, int layer)
    {
        TracedPlane plane = _planes[layer];
        bool[] seen = new bool[_xs.Count];
        var beam = new List<int>();
        var candidates = new List<int>();
        foreach (int p in entries)
        {
            Measure(p, qx, qy, layer);
            seen[p] = true;
            PutInOrder(beam, p);
            PutInOrder(candidates, p);
            plane.Mark(_dot[layer][p], "frontier");
        }
        while (candidates.Count > 0)
        {
            int c = candidates[0];
            candidates.RemoveAt(0);
            if (beam.Count >= ef && Nearer(beam[^1], c))
            {
                break; // every point still waiting is farther than the worst of the beam
            }
            plane.Mark(_dot[layer][c], "active");
            foreach (int e in _links[layer][c])
            {
                if (seen[e])
                {
                    continue;
                }
                seen[e] = true;
                Measure(e, qx, qy, layer);
                if (beam.Count < ef || Nearer(e, beam[^1]))
                {
                    PutInOrder(beam, e);
                    PutInOrder(candidates, e);
                    plane.Mark(_dot[layer][e], "frontier");
                    if (beam.Count > ef)
                    {
                        int dropped = beam[^1];
                        beam.RemoveAt(beam.Count - 1);
                        if (dropped != c)
                        {
                            plane.Mark(_dot[layer][dropped], "visited");
                        }
                    }
                }
                else
                {
                    plane.Mark(_dot[layer][e], "visited");
                }
            }
            plane.Mark(_dot[layer][c], beam.Contains(c) ? "frontier" : "visited");
        }
        return beam;
    }

    // -- building ------------------------------------------------------------------

    /// <summary>The top layer of a new point: one layer higher with probability 1/m, again and again.</summary>
    private int TossLevel()
    {
        int level = 0;
        while (level < _planes.Count - 1 && _prng.NextInt(_m) == 0)
        {
            level++;
        }
        return level;
    }

    private int Capacity(int layer) => layer == 0 ? 2 * _m : _m;

    /// <summary>A link's name, the same whichever end it is seen from.</summary>
    private static string LinkName(int a, int b) => $"{Names[Math.Min(a, b)]}-{Names[Math.Max(a, b)]}";

    private void Link(int a, int b, int layer)
    {
        _links[layer][a].Add(b);
        _links[layer][b].Add(a);
        _planes[layer].Path(LinkName(a, b), [(_xs[a], _ys[a]), (_xs[b], _ys[b])]);
    }

    private void Unlink(int a, int b, int layer)
    {
        _links[layer][a].Remove(b);
        _links[layer][b].Remove(a);
        _planes[layer].Path(LinkName(a, b), []);
    }

    /// <summary>Link the new point p to e. If e then has too many links, it gives up its longest one.</summary>
    private void Connect(int p, int e, int layer)
    {
        Link(p, e, layer);
        if (_links[layer][e].Count > Capacity(layer))
        {
            int longest = _links[layer][e][0];
            foreach (int other in _links[layer][e])
            {
                if (Between(e, other) >= Between(e, longest))
                {
                    longest = other;
                }
            }
            Unlink(e, longest, layer);
        }
    }

    /// <summary>Add a point: toss for its top layer, find its nearest neighbours in each of its layers, link to them.</summary>
    public int Insert(double x, double y)
    {
        int p = _xs.Count;
        _xs.Add(x);
        _ys.Add(y);
        int level = TossLevel();
        for (int layer = 0; layer < _planes.Count; layer++)
        {
            _links[layer].Add([]);
            _dot[layer].Add(-1);
        }
        for (int layer = level; layer >= 0; layer--)
        {
            _dot[layer][p] = _planes[layer].Add(x, y, Names[p].ToString());
        }
        if (Entry < 0)
        {
            Entry = p;
            _top = level;
            return p;
        }

        _far = Enumerable.Repeat(-1.0, _xs.Count).ToArray();
        List<int> nearest = [Entry];
        _t.Pause(); // the searches of an insertion are not shown; the query at the end is shown in full
        for (int layer = _top; layer > level; layer--)
        {
            nearest = SearchLayer(x, y, nearest, 1, layer);
        }
        _t.Resume();
        for (int layer = Math.Min(level, _top); layer >= 0; layer--)
        {
            _t.Pause();
            nearest = SearchLayer(x, y, nearest, _efConstruction, layer);
            _t.Resume();
            foreach (int e in nearest.Take(_m))
            {
                Connect(p, e, layer);
            }
        }
        if (level > _top)
        {
            Entry = p;
            _top = level;
        }
        return p;
    }

    // -- querying ------------------------------------------------------------------

    /// <summary>The up to <paramref name="ef"/> nearest points the index finds for the query, nearest first.</summary>
    public List<int> Search(double qx, double qy, int ef)
    {
        _far = Enumerable.Repeat(-1.0, _xs.Count).ToArray();
        Measured = 0;
        for (int layer = _top; layer >= 0; layer--)
        {
            _marker[layer] = _planes[layer].Add(qx, qy, "q", "diamond");
            _planes[layer].Mark(_marker[layer], "target");
        }
        List<int> nearest = [Entry];
        for (int layer = _top; layer > 0; layer--)
        {
            nearest = SearchLayer(qx, qy, nearest, 1, layer);
        }
        return SearchLayer(qx, qy, nearest, ef, 0);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "In the beam");
        t.Legend("active", "Following its links");
        t.Legend("visited", "Measured and passed over");
        t.Legend("path", "Answer");
        t.Legend("done", "True nearest, missed");
        t.Legend("target", "Query");
        var index = new Hnsw(t, input.GetProperty("extent").GetInt32(), input.GetProperty("layers").GetInt32(),
            input.GetProperty("m").GetInt32(), input.GetProperty("ef_construction").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()));
        foreach (JsonElement point in input.GetProperty("points").EnumerateArray())
        {
            index.Insert(point[0].GetDouble(), point[1].GetDouble());
        }
        t.Set("points", index.Count);
        if (index.Entry < 0)
        {
            return;
        }

        double qx = input.GetProperty("query")[0].GetDouble();
        double qy = input.GetProperty("query")[1].GetDouble();
        int ef = input.GetProperty("ef").GetInt32();
        t.Set("ef", ef);
        List<int> found = index.Search(qx, qy, ef);
        int answer = found[0];
        index._planes[0].Mark(index._dot[0][answer], "path");

        // Brute force for comparison: measure every point. Only a strictly nearer one counts as a miss.
        List<double> xs = index._xs;
        List<double> ys = index._ys;
        int truth = answer;
        for (int p = 0; p < index.Count; p++)
        {
            double dp = (xs[p] - qx) * (xs[p] - qx) + (ys[p] - qy) * (ys[p] - qy);
            double dt = (xs[truth] - qx) * (xs[truth] - qx) + (ys[truth] - qy) * (ys[truth] - qy);
            if (dp < dt)
            {
                truth = p;
            }
        }
        t.Set("brute force measures", index.Count);
        if (truth == answer)
        {
            t.Note($"{Names[answer]} is the true nearest neighbour, found after measuring {index.Measured} of {index.Count} points");
        }
        else
        {
            index._planes[0].Mark(index._dot[0][truth], "done");
            t.Note($"The search settled on {Names[answer]}, but {Names[truth]} is nearer: no link led from the beam to it");
        }
    }
}
