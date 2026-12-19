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
package topics.languagemodels;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.TracedQueue;
import algoviz.TracedSymbolQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PagedKvCache {
    private PagedKvCache() {}

    static List<String> wordsOf(String text) {
        List<String> words = new ArrayList<>();
        for (String word : text.trim().split("\\s+")) {
            if (!word.isEmpty()) {
                words.add(word);
            }
        }
        return words;
    }

    static final class Request {
        final String name;
        final int arrive;
        final List<String> prompt;
        final List<String> reply;
        final int row; // its row in the block tables
        List<String> tokens = new ArrayList<>(); // the tokens whose keys and values are in the cache
        int written; // how many reply tokens it has produced, kept across an eviction
        List<Integer> blocks = new ArrayList<>(); // the block table: the physical page of each logical page
        boolean toldToWait; // whether a note already said it is waiting for pages

        Request(Json spec, int row) {
            name = spec.get("name").asString();
            arrive = spec.get("arrive").asInt();
            prompt = wordsOf(spec.get("prompt").asString());
            reply = wordsOf(spec.get("reply").asString());
            this.row = row;
        }
    }

    /** Pages of pageSize slots, a reference count per page, a free list and a block table per request. */
    static final class PagedCache {
        private final Tracer t;
        final int pageSize;
        private final TracedGrid pages;
        private final TracedGrid blocks;
        final TracedQueue free;
        private final int[] refs;
        private final List<List<String>> users = new ArrayList<>();

        PagedCache(Tracer t, int pageCount, int pageSize, List<String> names, int maxPages) {
            this.t = t;
            this.pageSize = pageSize;
            List<String> pageLabels = new ArrayList<>();
            for (int p = 0; p < pageCount; p++) {
                pageLabels.add("page " + p);
            }
            List<String> pageColumns = new ArrayList<>();
            for (int s = 0; s < pageSize; s++) {
                pageColumns.add(Integer.toString(s + 1));
            }
            pageColumns.add("refs");
            pageColumns.add("used by");
            pages = t.table("pages", pageLabels, pageColumns);
            List<String> blockColumns = new ArrayList<>();
            for (int b = 0; b < maxPages; b++) {
                blockColumns.add((b * pageSize + 1) + "-" + (b * pageSize + pageSize));
            }
            blocks = t.table("block tables", names, blockColumns);
            free = t.queue("free pages");
            refs = new int[pageCount];
            for (int p = 0; p < pageCount; p++) {
                users.add(new ArrayList<>());
            }
            for (int p = 0; p < pageCount; p++) {
                free.push(p);
            }
        }

        int pageCount() {
            return refs.length;
        }

        /** Show how many requests use a page, and which. */
        private void showUsers(int page) {
            pages.set(page, pageSize, refs[page]);
            pages.mark(page, pageSize, refs[page] > 1 ? "visited" : "idle");
            if (!users.get(page).isEmpty()) {
                pages.setText(page, pageSize + 1, String.join(",", users.get(page)));
            } else {
                pages.clear(page, pageSize + 1);
            }
        }

        /** A page from the front of the free list, now used by the request alone. */
        private int take(Request request) {
            int page = free.pop();
            refs[page] = 1;
            users.set(page, new ArrayList<>(List.of(request.name)));
            showUsers(page);
            return page;
        }

        /** One more user for a page that holds the same tokens the request starts with. */
        void share(Request request, int page) {
            refs[page]++;
            users.get(page).add(request.name);
            showUsers(page);
            request.blocks.add(page);
            blocks.set(request.row, request.blocks.size() - 1, page);
            blocks.mark(request.row, request.blocks.size() - 1, "visited");
        }

        /** The request stops using a page; a page nobody uses goes back on the free list, emptied. */
        private void drop(Request request, int page) {
            refs[page]--;
            users.get(page).remove(request.name);
            if (refs[page] == 0) {
                for (int s = 0; s < pageSize; s++) {
                    pages.clear(page, s);
                }
                free.push(page);
            }
            showUsers(page);
        }

        /** Whether writing the request's next token needs a free page: a new one, or a private copy. */
        boolean needsPage(Request request) {
            int position = request.tokens.size();
            return position % pageSize == 0 || refs[request.blocks.get(position / pageSize)] > 1;
        }

        /** Write one token's keys and values. The caller makes sure a page is free if one is needed. */
        void append(Request request, String token) {
            int position = request.tokens.size();
            int block = position / pageSize;
            int slot = position % pageSize;
            if (slot == 0) {
                int fresh = take(request);
                request.blocks.add(fresh);
                blocks.set(request.row, block, fresh);
            } else if (refs[request.blocks.get(block)] > 1) {
                int shared = request.blocks.get(block);
                int copy = take(request);
                for (int s = 0; s < slot; s++) {
                    pages.setText(copy, s, request.tokens.get(block * pageSize + s));
                }
                t.note("Copy on write: " + request.name + " is about to write into page " + shared + ", which "
                        + (refs[shared] - 1) + " other request(s) also use, so it copies the page to page " + copy + " first");
                drop(request, shared);
                request.blocks.set(block, copy);
                blocks.set(request.row, block, copy);
                blocks.mark(request.row, block, "idle");
            }
            int page = request.blocks.get(block);
            request.tokens.add(token);
            pages.setText(page, slot, token);
        }

        /** Give back every page of a request that finished or was evicted. */
        void release(Request request) {
            for (int block = 0; block < request.blocks.size(); block++) {
                drop(request, request.blocks.get(block));
                blocks.clear(request.row, block);
                blocks.mark(request.row, block, "idle");
            }
            request.blocks = new ArrayList<>();
            request.tokens = new ArrayList<>();
        }
    }

    /** How many tokens two token lists start with in common. */
    static int commonPrefix(List<String> a, List<String> b) {
        int n = 0;
        while (n < a.size() && n < b.size() && a.get(n).equals(b.get(n))) {
            n++;
        }
        return n;
    }

    /** Admits waiting requests while there are pages for them, then lets every running request write one token. */
    static final class Server {
        private final Tracer t;
        private final PagedCache cache;
        private final TracedPlot chart;
        private final int maxLength;
        private final List<Request> requests;
        private final TracedSymbolQueue waiting;
        private final List<Request> running = new ArrayList<>(); // in the order they were admitted
        int peakPaged;
        int peakContiguous;

        Server(Tracer t, PagedCache cache, TracedPlot chart, int maxLength, List<Request> requests) {
            this.t = t;
            this.cache = cache;
            this.chart = chart;
            this.maxLength = maxLength;
            this.requests = requests;
            this.waiting = t.symbolQueue("waiting");
        }

        /** The request with this name. */
        private Request find(String name) {
            for (Request request : requests) {
                if (request.name.equals(name)) {
                    return request;
                }
            }
            throw new IllegalArgumentException("no request named " + name);
        }

        /** Everything the request's cache must hold: its prompt and the reply tokens written so far. */
        private static List<String> textOf(Request request) {
            List<String> text = new ArrayList<>(request.prompt);
            text.addAll(request.reply.subList(0, request.written));
            return text;
        }

        /** What admitting a request takes: the request it shares pages with (or null), how many it shares, and how many free pages it needs. */
        private record Plan(Request donor, int shared, int needed) {}

        /** Only whole pages of a common prefix are shared, or a last page that holds nothing but common prefix. */
        private Plan plan(Request request) {
            List<String> text = textOf(request);
            int size = cache.pageSize;
            Request donor = null;
            int shared = 0;
            int common = 0;
            for (Request other : running) {
                int n = commonPrefix(text, other.tokens);
                int pages = n / size;
                if (n % size != 0 && n == other.tokens.size()) {
                    pages++;
                }
                if (pages > shared) {
                    donor = other;
                    shared = pages;
                    common = n;
                }
            }
            int needed = (text.size() + size - 1) / size - shared;
            if (shared > 0 && common % size != 0 && text.size() > common) {
                needed++; // the shared last page will have to be copied before the rest of the prompt is written
            }
            return new Plan(donor, shared, needed);
        }

        /** Admit waiting requests in order while the free list holds the pages they need. */
        private void admit() {
            while (!waiting.isEmpty()) {
                Request request = find(waiting.front());
                Plan p = plan(request);
                if (p.needed() > cache.free.size()) {
                    if (!request.toldToWait) {
                        t.note(request.name + " waits: it needs " + p.needed() + " free page(s) and " + cache.free.size() + " are free");
                        request.toldToWait = true;
                    }
                    return;
                }
                request.toldToWait = false;
                waiting.pop();
                List<String> text = textOf(request);
                for (int block = 0; block < p.shared(); block++) {
                    cache.share(request, p.donor().blocks.get(block));
                }
                if (p.shared() > 0) {
                    int start = Math.min(p.shared() * cache.pageSize, p.donor().tokens.size());
                    request.tokens = new ArrayList<>(text.subList(0, start));
                    t.note(request.name + " starts with the same " + start + " tokens as " + p.donor().name + ": it shares "
                            + p.shared() + " page(s) instead of computing them again");
                }
                for (int i = request.tokens.size(); i < text.size(); i++) {
                    cache.append(request, text.get(i));
                }
                running.add(request);
            }
        }

        /** Free pages for the request by evicting the request admitted last. Returns whether that was the request itself. */
        private boolean evict(Request request) {
            Request victim = running.remove(running.size() - 1);
            t.note("No page is free: " + victim.name + ", admitted last, is evicted; its pages are freed and it "
                    + "waits to be computed again");
            cache.release(victim);
            waiting.push(victim.name);
            return victim == request;
        }

        /** Every running request writes its next reply token; a request with its whole reply finishes. */
        private void decode() {
            for (Request request : new ArrayList<>(running)) {
                if (!running.contains(request)) {
                    continue; // evicted earlier in this step
                }
                boolean evicted = false;
                while (!evicted && cache.needsPage(request) && cache.free.isEmpty()) {
                    evicted = evict(request);
                }
                if (evicted) {
                    continue;
                }
                cache.append(request, request.reply.get(request.written));
                request.written++;
                if (request.written == request.reply.size()) {
                    int length = request.tokens.size();
                    int pages = request.blocks.size();
                    t.note(request.name + " is done: " + length + " tokens in " + pages + " page(s), "
                            + (pages * cache.pageSize - length) + " slot(s) unused. A contiguous reservation of "
                            + maxLength + " would leave " + (maxLength - length) + " unused");
                    running.remove(request);
                    cache.release(request);
                }
            }
        }

        private void measure(int step) {
            int tokens = 0;
            for (Request request : running) {
                tokens += request.tokens.size();
            }
            int paged = (cache.pageCount() - cache.free.size()) * cache.pageSize;
            int contiguous = running.size() * maxLength;
            chart.add("tokens", step, tokens);
            chart.add("paged", step, paged);
            chart.add("contiguous", step, contiguous);
            peakPaged = Math.max(peakPaged, paged);
            peakContiguous = Math.max(peakContiguous, contiguous);
        }

        void serve() {
            boolean finishedAll = false;
            int step = 0;
            while (!finishedAll) {
                t.set("step", step);
                for (Request request : requests) {
                    if (request.arrive == step) {
                        waiting.push(request.name);
                    }
                }
                admit();
                decode();
                measure(step);
                step++;
                finishedAll = true;
                for (Request request : requests) {
                    if (request.written < request.reply.size()) {
                        finishedAll = false;
                    }
                }
            }
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Shared page");
        int pageSize = input.get("page_size").asInt();
        int pageCount = input.get("pages").asInt();
        int maxLength = input.get("max_length").asInt();
        List<Json> specs = input.get("requests").asList();
        List<String> names = new ArrayList<>();
        List<Request> requests = new ArrayList<>();
        for (int i = 0; i < specs.size(); i++) {
            names.add(specs.get(i).get("name").asString());
            requests.add(new Request(specs.get(i), i));
        }
        int maxPages = (maxLength + pageSize - 1) / pageSize;
        PagedCache cache = new PagedCache(t, pageCount, pageSize, names, maxPages);
        TracedPlot chart = t.plot("memory", List.of("tokens", "paged", "contiguous"), "step", "slots",
                new PlotOptions().steps("tokens", "paged", "contiguous"));
        chart.reference("pool", pageCount * pageSize);
        Server server = new Server(t, cache, chart, maxLength, requests);
        server.serve();
        t.note("At the peak, pages held " + server.peakPaged + " slots; contiguous reservations of " + maxLength
                + " would have needed " + server.peakContiguous + " of the " + (pageCount * pageSize) + " slots in the pool");
    }
}
