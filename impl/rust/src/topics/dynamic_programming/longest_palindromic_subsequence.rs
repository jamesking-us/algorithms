//! Longest palindromic subsequence: fill a table of answers for every substring, shortest first.

use algoviz::prelude::*;

/// One label per character.
fn labels(s: &[u8]) -> Vec<String> {
    s.iter().map(|&ch| (ch as char).to_string()).collect()
}

/// Return a longest subsequence of s that reads the same forwards and backwards.
fn longest_palindromic_subsequence(s: &str, t: &Tracer) -> String {
    let bytes = s.as_bytes();
    let n = bytes.len();
    let text = t.text("text", s);
    let mut dp = t.table("dp", &labels(bytes), &labels(bytes)); // dp[i][j]: the longest palindromic subsequence of s[i..j]
    for i in 0..n {
        dp.set(i, i, 1); // one character is a palindrome on its own
    }

    for length in 2..=n {
        t.set("length", length);
        let mut i = 0;
        while i + length <= n {
            let j = i + length - 1;
            text.range("window", i, j);
            if text.equal(i, &text, j) {
                if length == 2 {
                    dp.set(i, j, 2); // two equal characters with nothing between them
                } else {
                    let inside = dp.get(i + 1, j - 1);
                    dp.set(i, j, inside + 2); // the two ends wrap the best palindrome inside
                }
            } else {
                let below = dp.get(i + 1, j); // leave out the first character
                let left = dp.get(i, j - 1); // leave out the last character
                dp.set(i, j, below.max(left));
            }
            i += 1;
        }
    }
    text.range("window", 1, 0);
    if n == 0 {
        return String::new();
    }
    t.set("longest", dp.value(0, n - 1));

    // Walk back from the top right corner: matching ends are kept, other characters dropped.
    let mut front = Vec::new();
    let mut middle = Vec::new();
    let mut i = 0;
    let mut j = n - 1;
    while i <= j {
        if i == j {
            dp.mark(i, j, "path");
            text.mark(i, "path");
            middle = vec![bytes[i]];
            break;
        }
        if bytes[i] == bytes[j] {
            dp.mark(i, j, "path");
            text.mark(i, "path");
            text.mark(j, "path");
            front.push(bytes[i]);
            i += 1;
            j -= 1;
        } else if dp.value(i + 1, j) >= dp.value(i, j - 1) {
            dp.mark(i, j, "visited");
            text.mark(i, "rejected");
            i += 1;
        } else {
            dp.mark(i, j, "visited");
            text.mark(j, "rejected");
            j -= 1;
        }
    }
    let mut answer = front.clone();
    answer.extend(middle);
    answer.extend(front.iter().rev());
    let answer = String::from_utf8_lossy(&answer).into_owned();
    t.set("answer", answer.as_str());
    answer
}

pub fn run(input: &Json, t: &Tracer) {
    longest_palindromic_subsequence(input["text"].as_str(), t);
}
