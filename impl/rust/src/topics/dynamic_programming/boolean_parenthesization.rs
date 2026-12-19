//! Boolean parenthesization: in how many ways can brackets be put into T|F&T^F so that it comes out true?
//!
//! Two tables over the stretches of the expression: the ways each stretch can be true, and false.

use algoviz::prelude::*;

/// `expression` alternates operands (T, F) and operators (& | ^), starting and ending with an operand.
fn count_true(expression: &TracedText, t: &Tracer) -> i64 {
    let n = expression.size().div_ceil(2); // operand k is at position 2k, the operator after it at 2k + 1
    let mut names = Vec::new();
    for k in 0..n {
        names.push(format!("{}{}", expression.peek(2 * k), k + 1));
    }
    let mut when_true = t.table("true", &names, &names); // true[i][j]: the ways operands i..j can be bracketed to give T
    let mut when_false = t.table("false", &names, &names); // false[i][j]: the same for F

    for i in 0..n {
        if expression.get(2 * i) == 'T' {
            when_true.set(i, i, 1);
            when_false.set(i, i, 0);
        } else {
            when_true.set(i, i, 0);
            when_false.set(i, i, 1);
        }
    }

    for length in 2..=n {
        let mut i = 0;
        while i + length <= n {
            let j = i + length - 1;
            expression.range("stretch", 2 * i, 2 * j);
            let mut ways_true = 0;
            let mut ways_false = 0;
            for k in i..j {
                // The operator after operand k is applied last: to i..k on its left and k+1..j on its right.
                let op = expression.get(2 * k + 1);
                let left_true = when_true.get(i, k);
                let left_false = when_false.get(i, k);
                let right_true = when_true.get(k + 1, j);
                let right_false = when_false.get(k + 1, j);
                let both = (left_true + left_false) * (right_true + right_false); // every pairing of the two sides
                if op == '&' {
                    ways_true += left_true * right_true;
                    ways_false += both - left_true * right_true;
                } else if op == '|' {
                    ways_true += both - left_false * right_false;
                    ways_false += left_false * right_false;
                } else {
                    // '^'
                    ways_true += left_true * right_false + left_false * right_true;
                    ways_false += left_true * right_true + left_false * right_false;
                }
            }
            when_true.set(i, j, ways_true);
            when_false.set(i, j, ways_false);
            i += 1;
        }
    }
    expression.range("stretch", 1, 0);
    when_true.mark(0, n - 1, "done");
    t.set("ways to get true", when_true.value(0, n - 1));
    when_true.value(0, n - 1)
}

pub fn run(input: &Json, t: &Tracer) {
    let expression = t.text("expression", input["expression"].as_str());
    count_true(&expression, t);
}
