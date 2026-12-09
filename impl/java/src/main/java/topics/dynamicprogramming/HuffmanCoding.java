// Huffman coding: give frequent symbols short codes by joining the two lightest trees until one is left.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedPriorityQueue;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class HuffmanCoding {
    private HuffmanCoding() {}

    /** The code of every symbol, and a message written in those codes. */
    public record Encoding(Map<Character, String> codes, String encoded) {}

    /**
     * Join the trees of a forest, two at a time, into one Huffman tree and return its root.
     * Every symbol starts as a tree of one leaf that weighs its frequency. There must be at least one symbol.
     */
    public static TracedNode buildTree(String symbols, int[] frequencies, TracedNodes forest, Tracer t) {
        List<TracedNode> made = new ArrayList<>(); // every node by its number, which is the order of creation
        // Node numbers, lightest tree first; ties go to the older node.
        TracedPriorityQueue pending = t.priorityQueue("pending");
        for (int k = 0; k < symbols.length(); k++) {
            TracedNode leaf = forest.create(frequencies[k], String.valueOf(symbols.charAt(k)));
            leaf.note(String.valueOf(frequencies[k]));
            made.add(leaf);
            pending.push(leaf.id(), frequencies[k]);
        }

        while (pending.size() > 1) {
            TracedNode first = made.get(pending.pop());
            int lighter = first.value();
            TracedNode second = made.get(pending.pop());
            int heavier = second.value();
            TracedNode parent = forest.create(lighter + heavier); // the two lightest trees become one
            parent.setLeft(first);
            parent.setRight(second);
            made.add(parent);
            pending.push(parent.id(), lighter + heavier);
        }
        TracedNode root = made.get(pending.pop());
        forest.pointer("root", root);
        return root;
    }

    /** Read the codes off the tree: a step to the left is a 0, a step to the right is a 1. */
    public static void assignCodes(TracedNode node, String code, Map<Character, String> codes, String symbols) {
        if (node.left() == null) { // a leaf: the path that led here is its symbol's code
            if (code.isEmpty()) {
                code = "0"; // a lone symbol still needs one bit
            }
            codes.put(symbols.charAt(node.id()), code);
            node.note(code);
            node.mark("done");
            return;
        }
        assignCodes(node.left(), code + "0", codes, symbols);
        assignCodes(node.right(), code + "1", codes, symbols);
    }

    /**
     * Return the code of every symbol and the message written in those codes.
     * The message may use only the given symbols.
     */
    public static Encoding huffman(String symbols, int[] frequencies, String message, Tracer t) {
        TracedNodes forest = t.nodes("tree", "tree");
        TracedNode root = buildTree(symbols, frequencies, forest, t);
        Map<Character, String> codes = new HashMap<>();
        assignCodes(root, "", codes, symbols);

        int total = 0; // the bits needed for a text in which every symbol appears as often as its frequency says
        int fixed = 0; // the same text with a code of equal length for every symbol
        int width = 1;
        while ((1 << width) < symbols.length()) {
            width++;
        }
        for (int k = 0; k < symbols.length(); k++) {
            total += frequencies[k] * codes.get(symbols.charAt(k)).length();
            fixed += frequencies[k] * width;
        }
        t.set("bits", total);
        t.set("fixed-length bits", fixed);

        TracedText text = t.text("text", message);
        TracedText code = t.text("code", "");
        for (int i = 0; i < text.size(); i++) {
            char symbol = text.get(i);
            code.append(codes.get(symbol));
        }
        return new Encoding(codes, code.toString());
    }

    public static void run(Json input, Tracer t) {
        huffman(input.get("symbols").asString(), input.get("frequencies").asIntArray(), input.get("message").asString(), t);
    }
}
