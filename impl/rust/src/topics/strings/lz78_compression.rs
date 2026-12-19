//! LZ78 compression: send each new phrase as the number of the longest phrase already known and one more character.

use algoviz::prelude::*;

const INDEX: usize = 0; // the rows of the output table: one column for each pair sent
const CHAR: usize = 1;
const NONE: &str = "-"; // the character of a last pair that has none: the input ended inside a known phrase

/// One pair sent: the number of a known phrase and the character after it ("" for none).
type Pair = (i64, String);

/// The phrases with their numbers, kept as a trie: the path from the root to a node spells its phrase.
///
/// Phrase 0 is the empty phrase, at the root. A phrase one character longer is a child,
/// reached through a link named by that character.
struct Dictionary {
    nodes: TracedNodes,
    root: Node,
    phrases: Vec<String>, // by number
    by_index: Vec<Node>,
}

impl Dictionary {
    fn new(t: &Tracer) -> Dictionary {
        let mut nodes = t.nodes("dictionary", "tree");
        let root = nodes.create_labelled(0, "·");
        nodes.note(root, "0");
        Dictionary { nodes, root, phrases: vec![String::new()], by_index: vec![root] }
    }

    /// Give the phrase of `parent` followed by `ch` the next number.
    fn add(&mut self, parent: Node, ch: char) -> Node {
        let index = self.phrases.len();
        let phrase = format!("{}{ch}", self.phrases[self.nodes.peek(parent) as usize]);
        let node = self.nodes.create_labelled(index, &phrase);
        self.nodes.note(node, index.to_string());
        self.nodes.set_child(parent, &ch.to_string(), node);
        self.phrases.push(phrase);
        self.by_index.push(node);
        node
    }
}

/// Read the longest known phrase plus one character, send that as a pair, and add it to the dictionary.
fn compress(source: &TracedText, dictionary: &mut Dictionary, output: &mut TracedGrid) -> Vec<Pair> {
    let mut pairs = Vec::new();
    let n = source.size();
    let mut start = 0; // where the current phrase begins
    let mut node = dictionary.root;
    dictionary.nodes.pointer("phrase", node);
    for i in 0..n {
        let ch = source.get(i);
        let longer = dictionary.nodes.child(node, &ch.to_string());
        if let Some(longer) = longer {
            node = longer; // the phrase so far, one character longer, is known: keep going
            dictionary.nodes.pointer("phrase", node);
            source.range("phrase", start, i);
            continue;
        }
        // The longest known phrase followed by ch is new: send it as a pair and learn it.
        let index = dictionary.nodes.value(node);
        let column = pairs.len();
        output.set(INDEX, column, index);
        output.set_text(CHAR, column, &ch.to_string());
        pairs.push((index, ch.to_string()));
        dictionary.add(node, ch);
        source.range("encoded part", 0, i);
        if i > start {
            source.range("phrase", 0, -1);
        }
        start = i + 1;
        node = dictionary.root;
        dictionary.nodes.pointer("phrase", node);
    }
    if node != dictionary.root {
        // The input ended inside a phrase that is already known: send its number with no character.
        let index = dictionary.nodes.value(node);
        let column = pairs.len();
        output.set(INDEX, column, index);
        output.set_text(CHAR, column, NONE);
        pairs.push((index, String::new()));
        source.range("encoded part", 0, n - 1);
        source.range("phrase", 0, -1);
    }
    dictionary.nodes.drop("phrase");
    pairs
}

/// Rebuild the text from the pairs alone. Pair k teaches the decoder phrase k: phrase `index` plus the character.
fn decompress(
    output: &TracedGrid,
    pairs: &[Pair],
    dictionary: &Dictionary,
    decoded: &mut TracedText,
    t: &Tracer,
) -> String {
    let nodes = &dictionary.nodes;
    nodes.mark(dictionary.root, "visited");
    for k in 0..pairs.len() {
        let index = output.get(INDEX, k) as usize;
        output.get(CHAR, k);
        let ch = &pairs[k].1; // the table shows the character; the pairs keep it
        nodes.pointer("pair", dictionary.by_index[index]);
        decoded.append(&format!("{}{ch}", dictionary.phrases[index]));
        if !ch.is_empty() {
            nodes.mark(dictionary.by_index[k + 1], "visited"); // learned: phrase `index` followed by ch
        }
    }
    nodes.drop("pair");
    t.note(format!("The decoder rebuilt the text and learned the same {} phrases", dictionary.phrases.len() - 1));
    decoded.as_str().to_string()
}

pub fn run(input: &Json, t: &Tracer) {
    let text = input["text"].as_str();
    t.legend("visited", "Learned");
    let source = t.text("input", text);
    let mut dictionary = Dictionary::new(t);
    // At most one pair per character, so the output has room for as many pairs as the input has characters.
    let columns: Vec<String> = (0..text.len()).map(|k| (k + 1).to_string()).collect();
    let mut output = t.table("output", &["index", "char"], &columns);
    let pairs = compress(&source, &mut dictionary, &mut output);
    t.note(format!("{} characters became {} pairs", text.len(), pairs.len()));
    let mut decoded = t.text("decoded", "");
    decompress(&output, &pairs, &dictionary, &mut decoded, t);
}
