// Traces and spans: a trace arrives as a flat list of span records, each naming its parent. Link the
// records into a tree, then walk it bottom-up: a span's time is its end minus its start, its self time is
// what is left once the stretches covered by its children are taken out, and its tokens add up over its
// subtree. The slowest path follows the longest child down from the root.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class TraceTree {
    private TraceTree() {}

    private static final int START = 0, END = 1, TIME = 2, SELF = 3, TOKENS = 4, ALL_TOKENS = 5; // the columns of the table

    public static final class Span {
        final int id;
        final int parentId; // 0 for a root
        final String name;
        final int start;
        final int end;
        final int tokens;
        final int row; // its row of the table
        final TracedNode view; // its node on screen
        final List<Span> children = new ArrayList<>();
        boolean orphan; // true if its parent is not in the trace
        int time;
        int selfTime;
        int allTokens;

        Span(Json record, int row, TracedNode view) {
            this.id = record.get("id").asInt();
            this.parentId = record.get("parent").asInt();
            this.name = record.get("name").asString();
            this.start = record.get("start").asInt();
            this.end = record.get("end").asInt();
            this.tokens = record.get("tokens").asInt();
            this.row = row;
            this.view = view;
        }
    }

    /**
     * Make a span of each record and hang it under its parent. Return the roots, in input order: the
     * spans with no parent, and the orphans whose parent is not in the trace.
     */
    public static List<Span> assemble(List<Json> records, TracedNodes nodes, TracedGrid table, Tracer t) {
        List<Span> spans = new ArrayList<>();
        Map<Integer, Span> byId = new HashMap<>();
        for (Json record : records) {
            int row = spans.size();
            Span span = new Span(record, row, nodes.create(record.get("id").asInt(), record.get("name").asString()));
            table.set(row, START, span.start);
            table.set(row, END, span.end);
            table.set(row, TOKENS, span.tokens);
            spans.add(span);
            byId.put(span.id, span);
        }
        List<Span> roots = new ArrayList<>();
        for (Span span : spans) {
            if (span.parentId == 0) {
                roots.add(span);
            } else if (byId.containsKey(span.parentId)) {
                byId.get(span.parentId).children.add(span);
            } else {
                span.orphan = true;
                span.view.mark("rejected");
                t.note("Span " + span.id + " (" + span.name + ") names parent " + span.parentId
                        + ", which is not in the trace: it is an orphan, kept as a root of its own");
                roots.add(span);
            }
        }
        for (Span span : spans) {
            if (!span.children.isEmpty()) {
                byStart(span.children);
                List<TracedNode> views = new ArrayList<>();
                for (Span child : span.children) {
                    views.add(child.view);
                }
                span.view.setChildren(views);
            }
        }
        return roots;
    }

    /** Insertion sort by start time; spans that start together stay in input order. */
    private static void byStart(List<Span> children) {
        for (int i = 1; i < children.size(); i++) {
            Span span = children.get(i);
            int j = i;
            while (j > 0 && children.get(j - 1).start > span.start) {
                children.set(j, children.get(j - 1));
                j--;
            }
            children.set(j, span);
        }
    }

    /** Post-order: finish the children, then fill in this span's time, self time and subtree tokens. */
    public static void measure(Span span, TracedGrid table) {
        span.view.mark("active");
        span.allTokens = span.tokens;
        int covered = 0; // how much of this span its children cover; they may overlap each other
        int reached = span.start; // the children cover everything up to here, as far as they have been counted
        for (Span child : span.children) {
            measure(child, table);
            span.allTokens += child.allTokens;
            int begin = Math.max(child.start, reached);
            int finish = Math.min(child.end, span.end);
            if (finish > begin) {
                covered += finish - begin;
                reached = finish;
            }
        }
        span.time = span.end - span.start;
        span.selfTime = span.time - covered;
        table.set(span.row, TIME, span.time);
        table.set(span.row, SELF, span.selfTime);
        table.set(span.row, ALL_TOKENS, span.allTokens);
        span.view.note(span.time + " ms");
        span.view.mark(span.orphan ? "rejected" : "visited");
    }

    /**
     * From the root, step into the longest child, until a span spends more time in itself than in any
     * one child. Return the spans on the path.
     */
    public static List<Span> slowestPath(Span root, TracedGrid table) {
        List<Span> path = new ArrayList<>();
        Span span = root;
        while (true) {
            path.add(span);
            span.view.mark("path");
            Span longest = null;
            for (Span child : span.children) {
                if (longest == null || child.time > longest.time) {
                    longest = child;
                }
            }
            if (longest == null || longest.time < span.selfTime) {
                table.mark(span.row, SELF, "path");
                return path;
            }
            span = longest;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Orphan");
        t.legend("path", "Slowest path");
        List<Json> records = input.get("spans").asList();
        TracedNodes nodes = t.nodes("trace", "tree");
        List<String> rows = new ArrayList<>();
        for (Json record : records) {
            rows.add(record.get("id").asInt() + " " + record.get("name").asString());
        }
        TracedGrid table = t.table("spans", rows, List.of("start", "end", "time", "self time", "tokens", "all tokens"));
        List<Span> roots = assemble(records, nodes, table, t);
        if (roots.isEmpty()) {
            t.note("No span is a root: the parent links run in a circle");
            return;
        }
        for (Span root : roots) {
            measure(root, table);
        }
        Span main = roots.get(0);
        List<Span> path = slowestPath(main, table);
        Span last = path.get(path.size() - 1);
        t.note("The run took " + main.time + " ms and " + main.allTokens + " tokens. The slowest path ends at span "
                + last.id + " (" + last.name + "), with " + last.selfTime + " ms of its own");
    }
}
