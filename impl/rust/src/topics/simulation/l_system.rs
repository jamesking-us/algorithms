//! L-systems: rewrite every symbol of a word by its rule, generation after generation, then draw the word with a turtle.
//!
//! The rules are applied to all symbols at once; a symbol with no rule is copied. The turtle reads
//! the final word: F and G draw a step forward, + and - turn left and right by a fixed angle,
//! [ saves the turtle's position and heading on a stack and ] returns to the saved state, which
//! is how a word draws branches. Other symbols only steer the rewriting.

use algoviz::prelude::*;

const LONGEST_SHOWN: usize = 20; // longer words are rewritten without being shown

type Rules = Vec<(char, String)>;

/// Round to nine decimals, so that 16.000000000000004 is 16 and the dust of cos(90°) does not pile up.
fn snap(v: f64) -> f64 {
    (v * 1e9 + 0.5).floor() / 1e9
}

fn replacement(rules: &Rules, symbol: char) -> String {
    for (from, to) in rules {
        if *from == symbol {
            return to.clone();
        }
    }
    symbol.to_string()
}

/// One generation: every symbol replaced by its rule, all at once.
fn rewrite(word: &str, rules: &Rules) -> String {
    let mut out = String::new();
    for symbol in word.chars() {
        out += &replacement(rules, symbol);
    }
    out
}

/// The same, symbol by symbol, on texts that are shown.
fn rewrite_shown(before: &TracedText, after: &mut TracedText, rules: &Rules) {
    for i in 0..before.size() {
        let symbol = before.get(i);
        after.append(&replacement(rules, symbol));
    }
}

/// Rewrite the axiom `generations` times. Returns the word; `shown` is left holding the index of its text if
/// it is short enough to be shown, or nothing.
fn grow(
    t: &Tracer,
    texts: &mut Vec<TracedText>,
    shown: &mut Option<usize>,
    axiom: &str,
    rules: &Rules,
    generations: i64,
) -> String {
    texts.push(t.text("generation 0", axiom));
    *shown = Some(0);
    let mut word = axiom.to_string();
    for generation in 1..=generations {
        let after = rewrite(&word, rules);
        if let Some(before) = *shown
            && after.len() <= LONGEST_SHOWN
        {
            let mut text = t.text(&format!("generation {generation}"), "");
            text.align(&texts[0], 0);
            rewrite_shown(&texts[before], &mut text, rules);
            texts.push(text);
            *shown = Some(texts.len() - 1);
        } else if shown.is_some() {
            t.note(format!(
                "Generation {} has {} symbols: too long to show, so it is rewritten off screen.",
                generation,
                after.len()
            ));
            *shown = None;
        }
        word = after;
        t.set("generation", generation);
        t.set("symbols", word.len());
    }
    word
}

/// Walk the turtle along the word, one unit per step. Returns the number of steps drawn.
fn draw(
    plane: &mut TracedPlane,
    saved: &mut TracedStack<usize>,
    word: &str,
    text: Option<&TracedText>,
    angle: f64,
    heading: f64,
) -> i64 {
    let turn = angle * fmath::PI / 180.0;
    let mut direction = heading * fmath::PI / 180.0;
    let mut x = 0.0; // the turtle is at the end of the line being drawn
    let mut y = 0.0;
    let mut stroke = 0;
    plane.extend("stroke 0", x, y);
    let mut states: Vec<(f64, f64, f64)> = Vec::new(); // what each point on the saved stack stands for
    let mut steps = 0;
    for (i, symbol) in word.bytes().enumerate() {
        if let Some(text) = text {
            text.pointer("turtle", i);
        }
        if symbol == b'F' || symbol == b'G' {
            x = snap(x + fmath::cos(direction));
            y = snap(y + fmath::sin(direction));
            plane.extend(&format!("stroke {stroke}"), x, y);
            steps += 1;
        } else if symbol == b'+' {
            direction += turn; // turn left
        } else if symbol == b'-' {
            direction -= turn; // turn right
        } else if symbol == b'[' {
            states.push((x, y, direction));
            saved.push(plane.add(x, y)); // a dot marks the saved position
        } else if symbol == b']' {
            (x, y, direction) = states.pop().unwrap();
            plane.remove(saved.pop());
            stroke += 1; // the turtle jumped back: the next steps start a new line
            plane.extend(&format!("stroke {stroke}"), x, y);
        }
    }
    if let Some(text) = text {
        text.pointer("turtle", -1);
    }
    steps
}

pub fn run(input: &Json, t: &Tracer) {
    let mut rules = Rules::new();
    for rule in input["rules"].as_array() {
        rules.push((rule[0].as_str().chars().next().unwrap(), rule[1].as_str().to_string()));
    }
    let mut texts = Vec::new();
    let mut shown = None;
    let word = grow(t, &mut texts, &mut shown, input["axiom"].as_str(), &rules, input["generations"].as_i64());
    let mut plane = t.plane("drawing", &input["plane"]);
    let mut saved = t.stack("saved");
    let steps = draw(
        &mut plane,
        &mut saved,
        &word,
        shown.map(|k| &texts[k]),
        input["angle"].as_f64(),
        input["heading"].as_f64(),
    );
    t.set("steps drawn", steps);
}
