// The agent loop: call the model, run the tools it asks for, append the results to the transcript, and
// repeat until the model answers without a tool call or the harness stops the loop (a turn limit, or the
// same call returning the same result several times in a row). The model here is a stand-in: a short
// table of rules that looks only at the results of the last turn. A token is a word.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class AgentLoop {
    private AgentLoop() {}

    private static final int ROLE = 0, TOKENS = 1, CONTEXT = 2; // the columns of the transcript
    private static final int HITS = 0, READS = 1; // the columns of the files table
    private static final int FIRED = 0; // the column of the rules table

    /**
     * One line of the stand-in model. after is "user" or the tool whose result came last; has is a word
     * the last results must hold, or "" for any; no calls means: answer.
     */
    public record Rule(String after, String has, List<List<String>> calls, String answer) {}

    /** A message of the transcript. */
    public record Message(String role, String content) {}

    /**
     * Why the loop stopped ("answered", "max turns" or "doom loop"), the answer ("" if there is none),
     * the number of turns, and the transcript.
     */
    public record Outcome(String reason, String answer, int turns, List<Message> messages) {}

    private static List<String> split(String text) {
        List<String> words = new ArrayList<>();
        for (String word : text.split(" ")) {
            if (!word.isEmpty()) {
                words.add(word);
            }
        }
        return words;
    }

    /** The calls of one turn as text: "read a.txt; read b.txt". */
    private static String show(List<List<String>> calls) {
        List<String> parts = new ArrayList<>();
        for (List<String> call : calls) {
            parts.add(String.join(" ", call));
        }
        return String.join("; ", parts);
    }

    /** The value of a word of one to six digits, or -1 if it is anything else. */
    private static int number(String word) {
        if (word.length() < 1 || word.length() > 6) {
            return -1;
        }
        int value = 0;
        for (char ch : word.toCharArray()) {
            if (ch < '0' || ch > '9') {
                return -1;
            }
            value = value * 10 + (ch - '0');
        }
        return value;
    }

    /** Replace a placeholder: "$2" stands for the second word of the last results, "?" if there is none. */
    private static String fill(String word, List<String> seen) {
        if (word.length() == 2 && word.charAt(0) == '$' && word.charAt(1) >= '1' && word.charAt(1) <= '9') {
            int k = word.charAt(1) - '1';
            return k < seen.size() ? seen.get(k) : "?";
        }
        return word;
    }

    /** A rule as one line of text, for the rules table. */
    private static String describe(Rule rule) {
        String when = "after " + rule.after();
        if (!rule.has().isEmpty()) {
            when += " with " + rule.has();
        }
        if (rule.calls().isEmpty()) {
            return when + ": answer " + rule.answer();
        }
        return when + ": " + show(rule.calls());
    }

    /**
     * The stand-in for a language model: the number of the first rule that fits what came last, or -1.
     * after is "user" or the tool whose result came last, and seen the words of the last results.
     */
    public static int scriptedModel(List<Rule> rules, String after, List<String> seen) {
        for (int k = 0; k < rules.size(); k++) {
            Rule rule = rules.get(k);
            if (rule.after().equals(after) && (rule.has().isEmpty() || seen.contains(rule.has()))) {
                return k;
            }
        }
        return -1;
    }

    /** A few named files, and the tools that work on them. */
    private static final class Environment {
        private final List<String> names;
        private final List<String> contents;
        private final TracedGrid table;

        Environment(Tracer t, List<String> names, List<String> contents) {
            this.names = names;
            this.contents = contents;
            List<String> labels = new ArrayList<>();
            for (int f = 0; f < names.size(); f++) {
                labels.add(names.get(f) + ": " + contents.get(f));
            }
            table = t.table("files", labels, List.of("hits", "reads"));
        }

        /** Execute one tool call and return its result as text. */
        String runTool(List<String> call) {
            String tool = call.get(0);
            if (tool.equals("search") && call.size() == 2) { // the names of the files that hold the word
                List<String> found = new ArrayList<>();
                for (int f = 0; f < names.size(); f++) {
                    if (split(contents.get(f)).contains(call.get(1))) {
                        table.set(f, HITS, table.value(f, HITS) + 1);
                        found.add(names.get(f));
                    }
                }
                return found.isEmpty() ? "no match" : String.join(" ", found);
            }
            if (tool.equals("read") && call.size() == 2) { // the whole of one file
                for (int f = 0; f < names.size(); f++) {
                    if (names.get(f).equals(call.get(1))) {
                        table.set(f, READS, table.value(f, READS) + 1);
                        return contents.get(f);
                    }
                }
                return "no such file";
            }
            if (tool.equals("add") && call.size() == 3) { // the sum of two numbers
                int a = number(call.get(1));
                int b = number(call.get(2));
                return a >= 0 && b >= 0 ? String.valueOf(a + b) : "not a number";
            }
            return "no such tool";
        }
    }

    /** Every message so far, in order. The whole of it is the context of the next model call. */
    private static final class Transcript {
        private final Tracer t;
        final TracedGrid table;
        final List<Message> messages = new ArrayList<>();
        int context = 0; // tokens in the transcript

        Transcript(Tracer t) {
            this.t = t;
            table = t.table("transcript", List.of(), List.of("role", "tokens", "context"));
        }

        /** Append a message and return its row. */
        int add(String role, String content) {
            messages.add(new Message(role, content));
            int row = table.addRow(messages.size() + ": " + content);
            table.setText(row, ROLE, role);
            table.mark(row, ROLE, role.equals("user") ? "target" : role.equals("model") ? "active" : "visited");
            int tokens = split(content).size();
            table.set(row, TOKENS, tokens);
            context += tokens;
            table.set(row, CONTEXT, context);
            t.set("context tokens", context);
            return row;
        }
    }

    /** Run the loop on one task. */
    public static Outcome agentLoop(Tracer t, String task, List<String> names, List<String> contents, List<Rule> rules,
            int maxTurns, int repeatLimit) {
        Environment env = new Environment(t, names, contents);
        List<String> descriptions = new ArrayList<>();
        for (Rule rule : rules) {
            descriptions.add(describe(rule));
        }
        TracedGrid ruleTable = t.table("rules", descriptions, List.of("fired"));
        Transcript transcript = new Transcript(t);
        transcript.add("user", task);
        String after = "user"; // what the model is answering: the user, or the tool whose result came last
        List<String> seen = split(task); // the words of the last results
        int turns = 0;
        int read = 0; // tokens the model has read over all its calls
        String previous = ""; // the calls and results of the turn before
        int repeats = 0;
        while (true) {
            if (turns == maxTurns) {
                t.note("The turn limit of " + maxTurns + " is reached: the harness stops the loop without an answer");
                return new Outcome("max turns", "", turns, transcript.messages);
            }
            turns++;
            t.set("turn", turns);
            read += transcript.context; // every call reads the whole transcript again
            t.set("tokens read", read);
            int k = scriptedModel(rules, after, seen);
            if (k >= 0) {
                ruleTable.set(k, FIRED, ruleTable.value(k, FIRED) + 1);
            }
            if (k < 0 || rules.get(k).calls().isEmpty()) { // no tool call: this is the answer, and the loop ends
                String answer = "I do not know";
                if (k >= 0) {
                    List<String> words = new ArrayList<>();
                    for (String word : split(rules.get(k).answer())) {
                        words.add(fill(word, seen));
                    }
                    answer = String.join(" ", words);
                }
                int last = transcript.add("model", answer);
                transcript.table.mark(last, ROLE, "done");
                return new Outcome("answered", answer, turns, transcript.messages);
            }
            List<List<String>> calls = new ArrayList<>();
            for (List<String> call : rules.get(k).calls()) {
                List<String> filled = new ArrayList<>();
                for (String word : call) {
                    filled.add(fill(word, seen));
                }
                calls.add(filled);
            }
            transcript.add("model", show(calls));
            if (calls.size() > 1) {
                t.note("One turn asks for " + calls.size()
                        + " tool calls that do not depend on each other: the harness may run them at the same time");
            }
            List<String> results = new ArrayList<>();
            int row = 0;
            for (List<String> call : calls) {
                String result = env.runTool(call);
                row = transcript.add("tool", result);
                results.add(result);
            }
            String outcome = show(calls) + " => " + String.join("; ", results);
            repeats = outcome.equals(previous) ? repeats + 1 : 1;
            previous = outcome;
            if (repeats == repeatLimit) {
                transcript.table.mark(row, ROLE, "rejected");
                t.note("The same call has returned the same result " + repeats
                        + " times in a row: the repeat detector stops the loop");
                return new Outcome("doom loop", "", turns, transcript.messages);
            }
            after = calls.get(calls.size() - 1).get(0);
            seen = split(String.join(" ", results));
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "User");
        t.legend("active", "Model");
        t.legend("visited", "Tool result");
        t.legend("done", "Final answer");
        t.legend("rejected", "Loop stopped");
        List<String> names = new ArrayList<>();
        List<String> contents = new ArrayList<>();
        for (Json file : input.get("files").asList()) {
            names.add(file.get(0).asString());
            contents.add(file.get(1).asString());
        }
        List<Rule> rules = new ArrayList<>();
        for (Json item : input.get("rules").asList()) {
            List<List<String>> calls = new ArrayList<>();
            for (Json call : item.get("calls").asList()) {
                List<String> words = new ArrayList<>();
                for (Json word : call.asList()) {
                    words.add(word.asString());
                }
                calls.add(words);
            }
            rules.add(new Rule(item.get("after").asString(), item.get("has").asString(), calls, item.get("answer").asString()));
        }
        agentLoop(t, input.get("task").asString(), names, contents, rules, input.get("max_turns").asInt(),
                input.get("repeat_limit").asInt());
    }
}
