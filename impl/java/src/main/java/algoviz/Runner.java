package algoviz;

import java.io.BufferedWriter;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;

/**
 * Runs topics and writes their traces.
 *
 * <p>Usage: java algoviz.Runner &lt;manifest&gt;. Each manifest line is:
 * topic-id TAB input-name TAB input-path TAB output-path
 */
public final class Runner {
    private Runner() {}

    public static void main(String[] args) throws Exception {
        if (args.length != 1) {
            System.err.println("usage: java algoviz.Runner <manifest>");
            System.exit(2);
        }
        for (String line : Files.readAllLines(Path.of(args[0]), StandardCharsets.UTF_8)) {
            if (line.isEmpty()) {
                continue;
            }
            String[] parts = line.split("\t");
            Method run = findTopic(parts[0]);
            Json input = Json.parse(Files.readString(Path.of(parts[2]), StandardCharsets.UTF_8));
            try (BufferedWriter out = Files.newBufferedWriter(Path.of(parts[3]), StandardCharsets.UTF_8)) {
                Tracer tracer = new Tracer(out);
                tracer.header(parts[0], parts[1]);
                run.invoke(null, input, tracer);
            }
        }
    }

    /** {@code sorting/quick-sort} is implemented by {@code topics.sorting.QuickSort.run}. */
    public static Method findTopic(String id) throws ReflectiveOperationException {
        String[] segments = id.split("/");
        StringBuilder name = new StringBuilder("topics");
        for (int k = 0; k < segments.length; k++) {
            name.append('.');
            if (k < segments.length - 1) {
                name.append(segments[k].replace("-", ""));
                continue;
            }
            for (String word : segments[k].split("-")) {
                name.append(Character.toUpperCase(word.charAt(0))).append(word.substring(1));
            }
        }
        return Class.forName(name.toString()).getMethod("run", Json.class, Tracer.class);
    }
}
