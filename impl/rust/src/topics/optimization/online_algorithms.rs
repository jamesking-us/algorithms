//! Online algorithms decide without seeing the future, and are judged by their competitive ratio: how much
//! worse they can do than the best decision made in hindsight. Ski rental (rent until the rent paid would reach
//! the price, then buy), the secretary problem (watch the first n/e candidates, then take the first better one)
//! and paging (least recently used against Belady's offline optimum).

use algoviz::prelude::*;

/// The number to two decimal places without trailing zeros, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value.abs() * 100.0 + 0.5).floor() as i64;
    let mut text = (hundredths / 100).to_string();
    if hundredths % 100 != 0 {
        text += &format!(".{}", hundredths % 100 / 10);
        if hundredths % 10 != 0 {
            text += &(hundredths % 10).to_string();
        }
    }
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

// -- Ski rental ------------------------------------------------------------------------------------

/// What renting at 1 a day and buying on the day the rent would reach the price costs over a season.
fn break_even_cost(days: i64, price: i64) -> i64 {
    if days < price { days } else { price - 1 + price }
}

fn ski_rental(input: &Json, t: &Tracer) {
    let price = input["price"].as_i64();
    let days = input["days"].as_i64();
    t.set("price", price);
    let chart = t.plot_with(
        "cost",
        &["rent, then buy", "best in hindsight"],
        "day",
        "cost so far",
        &PlotOptions { steps: &["rent, then buy", "best in hindsight"], ..Default::default() },
    );
    t.note(format!(
        "Skis cost {price} to buy or 1 a day to rent, and nobody knows how long the season will last. Rent until the rent paid plus one more day would reach the price, then buy"
    ));
    let mut paid = 0;
    let mut owned = false;
    for day in 1..=days {
        t.set("day", day);
        if !owned {
            if paid + 1 < price {
                paid += 1;
                t.set("decision", "rent");
            } else {
                paid += price;
                owned = true;
                t.set("decision", "buy");
                t.note(format!("Day {day}: {} days of rent plus one more would reach the price, so buy", day - 1));
            }
        }
        chart.add("rent, then buy", day, paid);
        chart.add("best in hindsight", day, day.min(price));
    }
    let best = days.min(price);
    t.note(format!(
        "The season lasted {days} days. Knowing that, the best choice costs {best}; the rule paid {paid}, {} times as much",
        decimal(paid as f64 / best as f64)
    ));
    // The same rule against every season the future might bring.
    let ratios = t.plot_with(
        "ratio",
        &["rent, then buy", "buy on day 1", "always rent"],
        "season length (days)",
        "cost / best in hindsight",
        &PlotOptions { log_y: true, ..Default::default() },
    );
    ratios.reference("twice the best", 2);
    for length in 1..=3 * price {
        let hindsight = length.min(price);
        ratios.add("rent, then buy", length, break_even_cost(length, price) as f64 / hindsight as f64);
        ratios.add("buy on day 1", length, price as f64 / hindsight as f64);
        ratios.add("always rent", length, length as f64 / hindsight as f64);
    }
    t.note(format!(
        "Whatever the season, the rule pays at most {} times the best: it is 2-competitive. Buying at once can pay {price} times the best, and renting has no limit at all",
        decimal((2 * price - 1) as f64 / price as f64)
    ));
}

// -- The secretary problem ---------------------------------------------------------------------------

/// Watch the first `skip` candidates without hiring, then hire the first who beats them all (or the last).
/// Returns the position hired.
fn hire(scores: &[i64], skip: usize) -> usize {
    let mut best_seen = 0;
    for &score in &scores[..skip] {
        best_seen = best_seen.max(score);
    }
    for (i, &score) in scores.iter().enumerate().skip(skip) {
        if score > best_seen {
            return i;
        }
    }
    scores.len() - 1
}

fn secretary(input: &Json, t: &Tracer) {
    let n = input["n"].as_i64();
    let trials = input["trials"].as_i64();
    let mut prng = Prng::new(input["seed"].as_u64());
    let skip = (n as f64 * fmath::exp(-1.0)) as i64; // n / e, rounded down
    let mut order: Vec<i64> = (1..=n).collect(); // scores: n is the best candidate
    prng.shuffle(&mut order);
    let candidates = t.array("candidates", order.clone());
    t.set("skip", skip);
    t.note(format!(
        "{n} candidates arrive one at a time, and each must be hired or turned away on the spot. Watch the first {skip} (n / e) without hiring, then hire the first who beats all of them"
    ));
    candidates.range("watched", 0, skip - 1);
    let mut best_seen = 0;
    let mut best_at: Option<i64> = None;
    for i in 0..skip {
        candidates.pointer("now", i);
        let score = candidates.get(i);
        if score > best_seen {
            best_seen = score;
            best_at = Some(i);
        }
    }
    candidates.pointer("now", -1);
    if let Some(best_at) = best_at {
        candidates.mark(best_at, "pivot");
        t.set("best watched", best_seen);
    }
    let mut hired = n - 1;
    for i in skip..n {
        candidates.pointer("now", i);
        let score = candidates.get(i);
        if score > best_seen {
            hired = i;
            break;
        }
        candidates.mark(i, "rejected");
    }
    candidates.pointer("now", -1);
    candidates.mark(hired, "target");
    let top = order.iter().position(|&s| s == n).unwrap() as i64;
    if hired == top {
        t.note(format!("Hired the candidate at position {}, the best of all {n}", hired + 1));
    } else {
        candidates.mark(top, "path");
        t.note(format!(
            "Hired the candidate at position {}, scoring {}; the best, {n}, was at position {}",
            hired + 1,
            order[hired as usize],
            top + 1
        ));
    }
    // Monte Carlo: how often each rule hires the very best, over many random orders.
    let chart = t.plot_with(
        "chance of hiring the best",
        &["observed"],
        "candidates watched first",
        "fraction of trials",
        &PlotOptions { y_range: Some((0.0, 1.0)), ..Default::default() },
    );
    chart.reference("1/e", fmath::exp(-1.0));
    let mut best_wins = 0;
    let mut best_skip = 0;
    for watched in 0..n {
        let mut wins = 0;
        for _ in 0..trials {
            prng.shuffle(&mut order);
            if order[hire(&order, watched as usize)] == n {
                wins += 1;
            }
        }
        chart.add("observed", watched, wins as f64 / trials as f64);
        if wins > best_wins {
            best_wins = wins;
            best_skip = watched;
        }
    }
    t.note(format!(
        "Over {trials} random orders for each rule, watching {best_skip} first did best, hiring the very best candidate in {best_wins} of {trials}. As n grows the best rule watches n / e and wins with probability 1/e, whatever the scores"
    ));
}

// -- Paging ----------------------------------------------------------------------------------------

/// Requests chosen by someone who watches LRU's frames and always asks for a page it does not hold.
fn adversary_requests(pages: usize, frames: usize, count: i64) -> String {
    let mut held: Vec<usize> = Vec::new(); // LRU order: least recently used first
    let mut requests = String::new();
    for _ in 0..count {
        let page = (0..pages).find(|p| !held.contains(p)).unwrap();
        requests.push((b'A' + page as u8) as char);
        if held.len() == frames {
            held.remove(0);
        }
        held.push(page);
    }
    requests
}

/// The next position after `now` at which the page is requested, or the length of the list if never.
fn next_use(requests: &[u8], now: usize, page: &str) -> usize {
    let wanted = page.as_bytes()[0];
    for (i, &request) in requests.iter().enumerate().skip(now + 1) {
        if request == wanted {
            return i;
        }
    }
    requests.len()
}

/// An empty frame if there is one; otherwise LRU's or Belady's choice of page to evict.
fn choose_victim(held: &[String], last_used: &[usize], requests: &[u8], now: usize, policy: usize) -> usize {
    if let Some(f) = held.iter().position(|page| page.is_empty()) {
        return f;
    }
    let mut victim = 0;
    for f in 1..held.len() {
        if policy == 0 {
            if last_used[f] < last_used[victim] {
                victim = f;
            }
        } else if next_use(requests, now, &held[f]) > next_use(requests, now, &held[victim]) {
            victim = f;
        }
    }
    victim
}

fn paging(input: &Json, t: &Tracer) {
    let frames = input["frames"].as_usize();
    let given = input.contains("requests");
    let requests = if given {
        input["requests"].as_str().to_string()
    } else {
        adversary_requests(frames + 1, frames, input["adversary"].as_i64())
    };
    let bytes = requests.as_bytes();
    let text = t.text("requests", requests.as_str());
    let columns: Vec<String> = (0..frames).map(|f| format!("frame {}", f + 1)).collect();
    let mut table = t.table("frames", &["LRU", "Belady"], &columns);
    let chart = t.plot_with(
        "faults",
        &["LRU", "Belady"],
        "request",
        "faults so far",
        &PlotOptions { steps: &["LRU", "Belady"], ..Default::default() },
    );
    let mut held: Vec<Vec<String>> = vec![vec![String::new(); frames]; 2]; // the page in each frame, per policy
    let mut last_used = vec![0; frames]; // for LRU
    let mut faults = [0, 0];
    let mut loaded: [Option<usize>; 2] = [None, None]; // the frame each policy loaded last, to unmark it
    if given {
        t.note(
            "LRU evicts the page used longest ago. Belady evicts the page needed furthest in the future, which only an offline policy can know",
        );
    } else {
        t.note(format!(
            "The requests come from an adversary who watches LRU and always asks for the one page of {} it does not hold. Belady sees the whole list in advance",
            frames + 1
        ));
    }
    for now in 0..bytes.len() {
        text.pointer("now", now);
        let page = text.get(now).to_string();
        for policy in 0..2 {
            let mut frame = None;
            for f in 0..frames {
                if held[policy][f] == page {
                    frame = Some(f);
                }
            }
            let frame = match frame {
                Some(frame) => frame,
                None => {
                    faults[policy] += 1;
                    let frame = choose_victim(&held[policy], &last_used, bytes, now, policy);
                    if let Some(old) = loaded[policy] {
                        table.mark(policy, old, "idle");
                    }
                    held[policy][frame] = page.clone();
                    table.set_text(policy, frame, &page);
                    table.mark(policy, frame, "target");
                    loaded[policy] = Some(frame);
                    frame
                }
            };
            if policy == 0 {
                last_used[frame] = now + 1;
            }
        }
        chart.add("LRU", now + 1, faults[0]);
        chart.add("Belady", now + 1, faults[1]);
    }
    text.pointer("now", -1);
    t.set("LRU faults", faults[0]);
    t.set("Belady faults", faults[1]);
    t.note(format!(
        "LRU faulted {} times and Belady {}. With {frames} frames no online policy can promise better than {frames} times Belady's count, and LRU keeps within that",
        faults[0], faults[1]
    ));
}

pub fn run(input: &Json, t: &Tracer) {
    let problem = input["problem"].as_str();
    if problem == "ski rental" {
        ski_rental(input, t);
    } else if problem == "secretary" {
        t.legend("pivot", "Best watched");
        t.legend("target", "Hired");
        t.legend("rejected", "Turned away");
        t.legend("path", "Best of all");
        secretary(input, t);
    } else {
        t.legend("target", "Just loaded");
        paging(input, t);
    }
}
