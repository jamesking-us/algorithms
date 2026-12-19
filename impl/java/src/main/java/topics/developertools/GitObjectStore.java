// Git object store: every object is kept under the hash of its own content. A blob is the content of
// one file, a tree is a directory listing (names and the hashes of blobs), and a commit names one tree, its
// parent commits and a message. Writing content that is already there finds the same hash and stores
// nothing, so a commit that changes one file adds one blob, one tree and one commit, and shares the rest.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class GitObjectStore {
    private GitObjectStore() {}

    /**
     * 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits. Java has no
     * unsigned 32-bit type, so the hash is held in a long.
     */
    public static long fnv1a(String text) {
        long h = 2166136261L;
        for (int i = 0; i < text.length(); i++) {
            h ^= text.charAt(i);
            h = (h * 16777619L) % 4294967296L;
        }
        return h;
    }

    /** Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it. */
    public static int fold16(long h) {
        return (int) ((h >> 16) ^ (h % 65536));
    }

    /** A 16-bit hash as four hexadecimal digits. */
    public static String hex4(int h) {
        String digits = "0123456789abcdef";
        StringBuilder out = new StringBuilder();
        for (int shift = 12; shift >= 0; shift -= 4) {
            out.append(digits.charAt((h >> shift) % 16));
        }
        return out.toString();
    }

    /** One object names another: the object, the object it names, and under which name. */
    public record Link(int source, int target, String name) {}

    /** A file of a snapshot: its name and its content. */
    public record File(String name, String content) {}

    /** One step of the history: a commit to make. */
    public record Step(String name, String branch, List<String> parents, List<File> files) {}

    /** The objects, each found by the hash of its content. With a picture, every write is shown on it. */
    public static final class Store {
        private final List<Integer> hashes = new ArrayList<>();
        private final List<String> contents = new ArrayList<>();
        private final List<Link> links = new ArrayList<>();
        private final List<Integer> touched = new ArrayList<>(); // what the commit being made has written or found
        private int found = 0; // how many writes found their object already stored
        private final TracedGraph picture; // null when nothing is drawn
        private final Tracer t;

        public Store(TracedGraph picture, Tracer t) {
            this.picture = picture;
            this.t = t;
        }

        public int size() {
            return hashes.size();
        }

        public int hash(int k) {
            return hashes.get(k);
        }

        public String content(int k) {
            return contents.get(k);
        }

        public List<Link> links() {
            return links;
        }

        public int found() {
            return found;
        }

        /**
         * Store this content under its hash, unless an object with that hash is already there. Return the
         * object's number.
         */
        public int put(String content) {
            int h = fold16(fnv1a(content));
            t.set("content", content);
            t.set("hash", hex4(h));
            for (int k = 0; k < hashes.size(); k++) {
                if (hashes.get(k) == h) {
                    found++;
                    show(k, "path");
                    return k;
                }
            }
            hashes.add(h);
            contents.add(content);
            show(hashes.size() - 1, "done");
            return hashes.size() - 1;
        }

        /**
         * Record that object `source` names object `target`. This is already said by the content of
         * `source`; the list is kept for the picture.
         */
        public void link(int source, int target, String name) {
            links.add(new Link(source, target, name));
            if (picture != null) {
                picture.markEdge(source, target, "visited");
                picture.labelEdge(source, target, name);
            }
        }

        private void show(int k, String state) {
            touched.add(k);
            if (picture != null) {
                picture.markNode(k, state);
            }
        }

        /** The commit is made: what it wrote or found is now simply in the store. */
        public void settle() {
            if (picture != null) {
                for (int k : touched) {
                    picture.markNode(k, "visited");
                }
            }
            touched.clear();
        }
    }

    /** The files in order of name (an insertion sort), so that one directory always gives one listing. */
    public static List<File> byName(List<File> files) {
        List<File> ordered = new ArrayList<>(files);
        for (int i = 1; i < ordered.size(); i++) {
            int j = i;
            while (j > 0 && ordered.get(j).name().compareTo(ordered.get(j - 1).name()) < 0) {
                File moved = ordered.get(j);
                ordered.set(j, ordered.get(j - 1));
                ordered.set(j - 1, moved);
                j--;
            }
        }
        return ordered;
    }

    /**
     * Write a snapshot: a blob for each file, a tree that lists them, and a commit that names the tree and
     * the parent commits. Return the commit object's number.
     */
    public static int commit(Store store, String message, List<File> files, List<Integer> parents) {
        StringBuilder listing = new StringBuilder("tree");
        List<String> names = new ArrayList<>(); // for each different blob in the tree, the file names it is listed under
        List<Integer> blobs = new ArrayList<>();
        for (File file : byName(files)) {
            int blob = store.put("blob " + file.content());
            listing.append(" ").append(file.name()).append("=").append(hex4(store.hash(blob)));
            int seen = blobs.indexOf(blob);
            if (seen >= 0) {
                names.set(seen, names.get(seen) + ", " + file.name()); // two files with the same content are one blob
            } else {
                blobs.add(blob);
                names.add(file.name());
            }
        }
        int stored = store.size();
        int tree = store.put(listing.toString());
        if (tree == stored) { // a new tree
            for (int k = 0; k < blobs.size(); k++) {
                store.link(tree, blobs.get(k), names.get(k));
            }
        }
        StringBuilder text = new StringBuilder("commit " + message + " tree=" + hex4(store.hash(tree)));
        for (int parent : parents) {
            text.append(" parent=").append(hex4(store.hash(parent)));
        }
        stored = store.size();
        int made = store.put(text.toString());
        if (made == stored) {
            store.link(made, tree, "tree");
            for (int parent : parents) {
                store.link(made, parent, "parent");
            }
        }
        return made;
    }

    /** Make every commit of the history, in order. Return the object number of each commit. */
    public static List<Integer> play(List<Step> history, Store store, Tracer t) {
        List<Integer> made = new ArrayList<>();
        List<String> names = new ArrayList<>();
        for (Step step : history) {
            names.add(step.name());
        }
        for (Step step : history) {
            List<Integer> parents = new ArrayList<>();
            for (String parent : step.parents()) {
                parents.add(made.get(names.indexOf(parent)));
            }
            int before = store.size();
            int found = store.found();
            t.set("commit", step.name());
            made.add(commit(store, step.name(), step.files(), parents));
            t.set("objects stored", store.size());
            int wrote = store.size() - before;
            if (store.found() > found) {
                t.note(step.name() + " wrote " + wrote + " new object" + (wrote != 1 ? "s" : "") + " and found "
                        + (store.found() - found) + " already stored");
            } else {
                t.note(step.name() + " wrote " + wrote + " new objects: nothing it needed was stored yet");
            }
            store.settle();
        }
        return made;
    }

    /**
     * Where each object goes in the picture: commits in a row at the top, the tree of each under its first
     * commit, blobs along the bottom.
     */
    private static Json drawing(List<Step> history, Store plan, List<Integer> commits) {
        int count = plan.size();
        double[] x = new double[count];
        double[] y = new double[count];
        boolean[] isCommit = new boolean[count];
        boolean[] isTree = new boolean[count];
        for (int i = 0; i < commits.size(); i++) {
            isCommit[commits.get(i)] = true;
            x[commits.get(i)] = (2.0 * i + 1) / (2.0 * commits.size());
            y[commits.get(i)] = history.get(i).branch().equals("main") ? 0.08 : 0.3;
        }
        int trees = 0;
        for (Link link : plan.links()) {
            if (link.name().equals("tree") && !isTree[link.target()]) {
                isTree[link.target()] = true;
                trees++;
                x[link.target()] = x[link.source()];
                y[link.target()] = 0.62;
            }
        }
        int blobs = count - commits.size() - trees;
        int seen = 0;
        List<String> nodes = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            if (!isCommit[k] && !isTree[k]) {
                x[k] = (2.0 * seen + 1) / (2.0 * blobs);
                y[k] = 0.94;
                seen++;
            }
            nodes.add("{\"label\": \"" + hex4(plan.hash(k)) + "\", \"x\": " + x[k] + ", \"y\": " + y[k] + "}");
        }
        List<String> edges = new ArrayList<>();
        for (Link link : plan.links()) {
            edges.add("[" + link.source() + ", " + link.target() + "]");
        }
        return Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes) + "], \"edges\": ["
                + String.join(", ", edges) + "]}");
    }

    private static List<Step> read(Json input) {
        List<Step> history = new ArrayList<>();
        for (Json entry : input.get("commits").asList()) {
            List<String> parents = new ArrayList<>();
            for (Json parent : entry.get("parents").asList()) {
                parents.add(parent.asString());
            }
            List<File> files = new ArrayList<>();
            for (Json file : entry.get("files").asList()) {
                files.add(new File(file.get(0).asString(), file.get(1).asString()));
            }
            history.add(new Step(entry.get("name").asString(), entry.get("branch").asString(), parents, files));
        }
        return history;
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Not written yet");
        t.legend("done", "Written by this commit");
        t.legend("path", "Already stored: found by its hash, not written again");
        t.legend("visited", "In the store");
        List<Step> history = read(input);
        // A first run, not shown, finds out which objects there will be, so that the picture has a place for each.
        Store plan = new Store(null, Tracer.none());
        List<Integer> commits = play(history, plan, Tracer.none());
        TracedGraph picture = t.graph("objects", drawing(history, plan, commits));
        for (int k = 0; k < picture.size(); k++) {
            picture.markNode(k, "rejected");
        }
        Store store = new Store(picture, t);
        play(history, store, t);
        int whole = 0;
        for (Step step : history) {
            whole += 2 + step.files().size();
        }
        t.note(history.size() + " snapshot" + (history.size() != 1 ? "s" : "") + " stored whole would be " + whole
                + " objects. Stored by content they are " + store.size());
    }
}
