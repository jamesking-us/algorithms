// A paged key-value cache. The cache memory is cut into fixed-size pages; each request keeps a block table
// that maps its token positions, a page at a time, to whichever physical pages it was given, and free pages wait
// in a free list. A request takes a new page only when its last one is full, so it wastes less than a page,
// where a contiguous reservation sized for the longest possible text wastes the rest of that reservation.
// Requests that start with the same tokens share the pages of that prefix: a page counts its users, and a
// request that wants to write into a shared page first copies it (copy on write). When no page is free, the
// request admitted last is evicted: its pages are freed and it waits to be computed again.
//
// The tokens are words from the input and the replies are scripted: the memory management is the real
// mechanism, there is no model.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class PagedKvCache
{
    private static List<string> WordsOf(string text) => text.Split(' ', StringSplitOptions.RemoveEmptyEntries).ToList();

    public sealed class Request(JsonElement spec, int row)
    {
        public string Name { get; } = spec.GetProperty("name").GetString()!;
        public int Arrive { get; } = spec.GetProperty("arrive").GetInt32();
        public List<string> Prompt { get; } = WordsOf(spec.GetProperty("prompt").GetString()!);
        public List<string> Reply { get; } = WordsOf(spec.GetProperty("reply").GetString()!);
        public int Row { get; } = row; // its row in the block tables
        public List<string> Tokens { get; set; } = []; // the tokens whose keys and values are in the cache
        public int Written { get; set; } // how many reply tokens it has produced, kept across an eviction
        public List<int> Blocks { get; set; } = []; // the block table: the physical page of each logical page
        public bool ToldToWait { get; set; } // whether a note already said it is waiting for pages
    }

    /// <summary>Pages of pageSize slots, a reference count per page, a free list and a block table per request.</summary>
    public sealed class PagedCache
    {
        private readonly Tracer _t;
        private readonly TracedGrid _pages;
        private readonly TracedGrid _blocks;
        private readonly int[] _refs;
        private readonly List<string>[] _users;

        public int PageSize { get; }
        public int PageCount => _refs.Length;
        public TracedQueue Free { get; }

        public PagedCache(Tracer t, int pageCount, int pageSize, List<string> names, int maxPages)
        {
            _t = t;
            PageSize = pageSize;
            _pages = t.Table("pages", Enumerable.Range(0, pageCount).Select(p => $"page {p}").ToList(),
                Enumerable.Range(1, pageSize).Select(s => s.ToString()).Concat(["refs", "used by"]).ToList());
            _blocks = t.Table("block tables", names,
                Enumerable.Range(0, maxPages).Select(b => $"{b * pageSize + 1}-{b * pageSize + pageSize}").ToList());
            Free = t.Queue("free pages");
            _refs = new int[pageCount];
            _users = Enumerable.Range(0, pageCount).Select(_ => new List<string>()).ToArray();
            for (int p = 0; p < pageCount; p++)
            {
                Free.Push(p);
            }
        }

        /// <summary>Show how many requests use a page, and which.</summary>
        private void ShowUsers(int page)
        {
            _pages.Set(page, PageSize, _refs[page]);
            _pages.Mark(page, PageSize, _refs[page] > 1 ? "visited" : "idle");
            if (_users[page].Count > 0)
            {
                _pages.SetText(page, PageSize + 1, string.Join(",", _users[page]));
            }
            else
            {
                _pages.Clear(page, PageSize + 1);
            }
        }

        /// <summary>A page from the front of the free list, now used by the request alone.</summary>
        private int Take(Request request)
        {
            int page = Free.Pop();
            _refs[page] = 1;
            _users[page] = [request.Name];
            ShowUsers(page);
            return page;
        }

        /// <summary>One more user for a page that holds the same tokens the request starts with.</summary>
        public void Share(Request request, int page)
        {
            _refs[page]++;
            _users[page].Add(request.Name);
            ShowUsers(page);
            request.Blocks.Add(page);
            _blocks.Set(request.Row, request.Blocks.Count - 1, page);
            _blocks.Mark(request.Row, request.Blocks.Count - 1, "visited");
        }

        /// <summary>The request stops using a page; a page nobody uses goes back on the free list, emptied.</summary>
        private void Drop(Request request, int page)
        {
            _refs[page]--;
            _users[page].Remove(request.Name);
            if (_refs[page] == 0)
            {
                for (int s = 0; s < PageSize; s++)
                {
                    _pages.Clear(page, s);
                }
                Free.Push(page);
            }
            ShowUsers(page);
        }

        /// <summary>Whether writing the request's next token needs a free page: a new one, or a private copy.</summary>
        public bool NeedsPage(Request request)
        {
            int position = request.Tokens.Count;
            return position % PageSize == 0 || _refs[request.Blocks[position / PageSize]] > 1;
        }

        /// <summary>Write one token's keys and values. The caller makes sure a page is free if one is needed.</summary>
        public void Append(Request request, string token)
        {
            int position = request.Tokens.Count;
            int block = position / PageSize, slot = position % PageSize;
            if (slot == 0)
            {
                int fresh = Take(request);
                request.Blocks.Add(fresh);
                _blocks.Set(request.Row, block, fresh);
            }
            else if (_refs[request.Blocks[block]] > 1)
            {
                int shared = request.Blocks[block];
                int copy = Take(request);
                for (int s = 0; s < slot; s++)
                {
                    _pages.SetText(copy, s, request.Tokens[block * PageSize + s]);
                }
                _t.Note($"Copy on write: {request.Name} is about to write into page {shared}, which "
                    + $"{_refs[shared] - 1} other request(s) also use, so it copies the page to page {copy} first");
                Drop(request, shared);
                request.Blocks[block] = copy;
                _blocks.Set(request.Row, block, copy);
                _blocks.Mark(request.Row, block, "idle");
            }
            int page = request.Blocks[block];
            request.Tokens.Add(token);
            _pages.SetText(page, slot, token);
        }

        /// <summary>Give back every page of a request that finished or was evicted.</summary>
        public void Release(Request request)
        {
            for (int block = 0; block < request.Blocks.Count; block++)
            {
                Drop(request, request.Blocks[block]);
                _blocks.Clear(request.Row, block);
                _blocks.Mark(request.Row, block, "idle");
            }
            request.Blocks = [];
            request.Tokens = [];
        }
    }

    /// <summary>How many tokens two token lists start with in common.</summary>
    public static int CommonPrefix(List<string> a, List<string> b)
    {
        int n = 0;
        while (n < a.Count && n < b.Count && a[n] == b[n])
        {
            n++;
        }
        return n;
    }

    /// <summary>Admits waiting requests while there are pages for them, then lets every running request write one token.</summary>
    public sealed class Server(Tracer t, PagedCache cache, TracedPlot chart, int maxLength, List<Request> requests)
    {
        private readonly TracedSymbolQueue _waiting = t.SymbolQueue("waiting");
        private readonly List<Request> _running = []; // in the order they were admitted

        public int PeakPaged { get; private set; }
        public int PeakContiguous { get; private set; }

        /// <summary>The request with this name.</summary>
        private Request Find(string name) => requests.First(r => r.Name == name);

        /// <summary>Everything the request's cache must hold: its prompt and the reply tokens written so far.</summary>
        private static List<string> TextOf(Request request) => [.. request.Prompt, .. request.Reply.Take(request.Written)];

        /// <summary>
        /// The running request it can share pages with, how many of that request's pages it shares, and how
        /// many free pages its admission takes. Only whole pages of a common prefix are shared, or a last page
        /// that holds nothing but common prefix.
        /// </summary>
        private (Request? Donor, int Shared, int Needed) Plan(Request request)
        {
            List<string> text = TextOf(request);
            int size = cache.PageSize;
            Request? donor = null;
            int shared = 0, common = 0;
            foreach (Request other in _running)
            {
                int n = CommonPrefix(text, other.Tokens);
                int pages = n / size;
                if (n % size != 0 && n == other.Tokens.Count)
                {
                    pages++;
                }
                if (pages > shared)
                {
                    (donor, shared, common) = (other, pages, n);
                }
            }
            int needed = (text.Count + size - 1) / size - shared;
            if (shared > 0 && common % size != 0 && text.Count > common)
            {
                needed++; // the shared last page will have to be copied before the rest of the prompt is written
            }
            return (donor, shared, needed);
        }

        /// <summary>Admit waiting requests in order while the free list holds the pages they need.</summary>
        private void Admit()
        {
            while (!_waiting.IsEmpty)
            {
                Request request = Find(_waiting.Front);
                (Request? donor, int shared, int needed) = Plan(request);
                if (needed > cache.Free.Count)
                {
                    if (!request.ToldToWait)
                    {
                        t.Note($"{request.Name} waits: it needs {needed} free page(s) and {cache.Free.Count} are free");
                        request.ToldToWait = true;
                    }
                    return;
                }
                request.ToldToWait = false;
                _waiting.Pop();
                List<string> text = TextOf(request);
                for (int block = 0; block < shared; block++)
                {
                    cache.Share(request, donor!.Blocks[block]);
                }
                if (shared > 0)
                {
                    int start = Math.Min(shared * cache.PageSize, donor!.Tokens.Count);
                    request.Tokens = text.Take(start).ToList();
                    t.Note($"{request.Name} starts with the same {start} tokens as {donor.Name}: it shares "
                        + $"{shared} page(s) instead of computing them again");
                }
                for (int i = request.Tokens.Count; i < text.Count; i++)
                {
                    cache.Append(request, text[i]);
                }
                _running.Add(request);
            }
        }

        /// <summary>Free pages for the request by evicting the request admitted last. Returns whether that was the request itself.</summary>
        private bool Evict(Request request)
        {
            Request victim = _running[^1];
            _running.RemoveAt(_running.Count - 1);
            t.Note($"No page is free: {victim.Name}, admitted last, is evicted; its pages are freed and it "
                + "waits to be computed again");
            cache.Release(victim);
            _waiting.Push(victim.Name);
            return victim == request;
        }

        /// <summary>Every running request writes its next reply token; a request with its whole reply finishes.</summary>
        private void Decode()
        {
            foreach (Request request in _running.ToList())
            {
                if (!_running.Contains(request))
                {
                    continue; // evicted earlier in this step
                }
                bool evicted = false;
                while (!evicted && cache.NeedsPage(request) && cache.Free.IsEmpty)
                {
                    evicted = Evict(request);
                }
                if (evicted)
                {
                    continue;
                }
                cache.Append(request, request.Reply[request.Written]);
                request.Written++;
                if (request.Written == request.Reply.Count)
                {
                    int length = request.Tokens.Count;
                    int pages = request.Blocks.Count;
                    t.Note($"{request.Name} is done: {length} tokens in {pages} page(s), "
                        + $"{pages * cache.PageSize - length} slot(s) unused. A contiguous reservation of "
                        + $"{maxLength} would leave {maxLength - length} unused");
                    _running.Remove(request);
                    cache.Release(request);
                }
            }
        }

        private void Measure(int step)
        {
            int tokens = 0;
            foreach (Request request in _running)
            {
                tokens += request.Tokens.Count;
            }
            int paged = (cache.PageCount - cache.Free.Count) * cache.PageSize;
            int contiguous = _running.Count * maxLength;
            chart.Add("tokens", step, tokens);
            chart.Add("paged", step, paged);
            chart.Add("contiguous", step, contiguous);
            PeakPaged = Math.Max(PeakPaged, paged);
            PeakContiguous = Math.Max(PeakContiguous, contiguous);
        }

        public void Serve()
        {
            bool finishedAll = false;
            int step = 0;
            while (!finishedAll)
            {
                t.Set("step", step);
                foreach (Request request in requests)
                {
                    if (request.Arrive == step)
                    {
                        _waiting.Push(request.Name);
                    }
                }
                Admit();
                Decode();
                Measure(step);
                step++;
                finishedAll = requests.All(request => request.Written >= request.Reply.Count);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Shared page");
        int pageSize = input.GetProperty("page_size").GetInt32();
        int pageCount = input.GetProperty("pages").GetInt32();
        int maxLength = input.GetProperty("max_length").GetInt32();
        List<JsonElement> specs = input.GetProperty("requests").EnumerateArray().ToList();
        List<string> names = specs.Select(spec => spec.GetProperty("name").GetString()!).ToList();
        List<Request> requests = specs.Select((spec, i) => new Request(spec, i)).ToList();
        int maxPages = (maxLength + pageSize - 1) / pageSize;
        var cache = new PagedCache(t, pageCount, pageSize, names, maxPages);
        TracedPlot chart = t.Plot("memory", ["tokens", "paged", "contiguous"], "step", "slots",
            steps: ["tokens", "paged", "contiguous"]);
        chart.Reference("pool", pageCount * pageSize);
        var server = new Server(t, cache, chart, maxLength, requests);
        server.Serve();
        t.Note($"At the peak, pages held {server.PeakPaged} slots; contiguous reservations of {maxLength} would "
            + $"have needed {server.PeakContiguous} of the {pageCount * pageSize} slots in the pool");
    }
}
