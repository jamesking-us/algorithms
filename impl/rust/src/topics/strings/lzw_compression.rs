//! LZW compression: grow a dictionary of phrases while coding, and send only the numbers of phrases.

use algoviz::prelude::*;

/// The phrases with their codes, kept as a trie: the path from the root to a node spells its phrase.
///
/// The node of a phrase is labelled with the phrase and shows its code beside it. A phrase
/// one character longer is a child of it, reached through a link named by that character.
struct Dictionary {
    nodes: TracedNodes,
    root: Node,
    phrases: Vec<String>, // by code
    by_code: Vec<Node>,
}

impl Dictionary {
    fn new(alphabet: &[u8], t: &Tracer) -> Dictionary {
        let mut nodes = t.nodes("dictionary", "tree");
        let root = nodes.create_labelled(-1, "·");
        let mut dictionary = Dictionary { nodes, root, phrases: Vec::new(), by_code: Vec::new() };
        for &ch in alphabet {
            dictionary.add(root, ch as char);
        }
        dictionary
    }

    /// Give the phrase of `parent` followed by `ch` the next free code.
    fn add(&mut self, parent: Node, ch: char) -> Node {
        let code = self.size();
        let mut phrase =
            if parent == self.root { String::new() } else { self.phrases[self.nodes.peek(parent) as usize].clone() };
        phrase.push(ch);
        let node = self.nodes.create_labelled(code, &phrase);
        self.nodes.note(node, code.to_string());
        self.nodes.set_child(parent, &ch.to_string(), node);
        self.phrases.push(phrase);
        self.by_code.push(node);
        node
    }

    fn size(&self) -> usize {
        self.phrases.len()
    }
}

/// Read the longest phrase already in the dictionary, send its code, and add that phrase plus the next character.
fn compress(source: &TracedText, dictionary: &mut Dictionary, output: &mut TracedList) -> Vec<i64> {
    let n = source.size();
    let mut start = 0; // where the current phrase begins
    let first = source.get(0);
    let mut node = dictionary.nodes.child(dictionary.root, &first.to_string()).unwrap();
    dictionary.nodes.pointer("phrase", node);
    source.range("phrase", 0, 0);
    for i in 1..n {
        let ch = source.get(i);
        let longer = dictionary.nodes.child(node, &ch.to_string());
        if let Some(longer) = longer {
            node = longer; // the phrase so far, one character longer, is known: keep going
            dictionary.nodes.pointer("phrase", node);
            source.range("phrase", start, i);
            continue;
        }
        let code = dictionary.nodes.value(node);
        output.append(code); // the longest known phrase ends before i: send its code
        source.range("sent", 0, i - 1);
        dictionary.add(node, ch);
        start = i;
        node = dictionary.nodes.child(dictionary.root, &ch.to_string()).unwrap();
        dictionary.nodes.pointer("phrase", node);
        source.range("phrase", i, i);
    }
    let code = dictionary.nodes.value(node);
    output.append(code);
    source.range("sent", 0, n - 1);
    source.range("phrase", 0, -1);
    dictionary.nodes.drop("phrase");
    output.items().to_vec()
}

/// Rebuild the text and, one step behind the encoder, the same dictionary.
///
/// The decoder starts knowing only the single characters, marked as learned. Each code
/// teaches it one more phrase: the phrase before followed by the first character of this one.
fn decompress(
    codes: &TracedList,
    dictionary: &Dictionary,
    alphabet_size: usize,
    decoded: &mut TracedText,
    t: &Tracer,
) -> String {
    let nodes = &dictionary.nodes;
    for code in 0..alphabet_size {
        nodes.mark(dictionary.by_code[code], "visited");
    }
    let mut known = alphabet_size;
    let mut previous = String::new();
    for k in 0..codes.size() {
        let code = codes.get(k) as usize;
        t.set("code", code);
        let phrase = if code < known {
            dictionary.phrases[code].clone()
        } else {
            // The encoder added this code just before sending it: the phrase before, plus its own first character.
            let first = previous.as_bytes()[0] as char;
            t.note(format!(
                "Code {code} is not known yet: it can only be {previous} plus its own first character, {first}"
            ));
            format!("{previous}{first}")
        };
        nodes.pointer("code", dictionary.by_code[code]);
        decoded.append(&phrase);
        if !previous.is_empty() {
            // learned: the phrase before plus the first character of this one
            nodes.mark(dictionary.by_code[known], "visited");
            known += 1;
        }
        previous = phrase;
    }
    nodes.drop("code");
    t.set("code", Json::Null);
    t.note(format!("The decoder rebuilt the text and learned the same {} phrases", dictionary.size()));
    decoded.as_str().to_string()
}

pub fn run(input: &Json, t: &Tracer) {
    let text = input["text"].as_str();
    let mut alphabet = text.as_bytes().to_vec(); // a real coder starts with all 256 byte values
    alphabet.sort();
    alphabet.dedup();
    t.legend("visited", "Learned");
    let source = t.text("input", text);
    let mut dictionary = Dictionary::new(&alphabet, t);
    let mut output = t.list::<i64>("output");
    let codes = compress(&source, &mut dictionary, &mut output);
    t.note(format!("{} characters became {} codes", text.len(), codes.len()));
    let mut decoded = t.text("decoded", "");
    decompress(&output, &dictionary, alphabet.len(), &mut decoded, t);
}
