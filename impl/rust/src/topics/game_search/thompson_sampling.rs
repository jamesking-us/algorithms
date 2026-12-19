//! Thompson sampling: run an A/B test by keeping a Beta distribution over each variant's unknown success
//! rate, drawing one sample from each, showing the next visitor the variant whose draw is highest, and
//! updating that variant's distribution with what the visitor did.

use algoviz::prelude::*;

const STATES: [&str; 4] = ["target", "frontier", "path", "visited"]; // the curves of variants A, B, C, D
const SAMPLES: i64 = 40; // each curve is drawn through SAMPLES + 1 points

/// A sample from Beta(wins + 1, losses + 1), the belief about a rate after that many wins and losses.
///
/// A sum of k exponential waits is a Gamma(k) sample, and X / (X + Y) for X ~ Gamma(a) and Y ~ Gamma(b) is
/// a Beta(a, b) sample. An exponential wait is -log of a uniform number. This works for whole-number
/// parameters, which is all a count of wins and losses can give.
fn beta_draw(wins: i64, losses: i64, prng: &mut Prng) -> f64 {
    let mut x = 0.0;
    for _ in 0..wins + 1 {
        x -= fmath::log(1.0 - prng.next_double());
    }
    let mut y = 0.0;
    for _ in 0..losses + 1 {
        y -= fmath::log(1.0 - prng.next_double());
    }
    x / (x + y)
}

/// The density of Beta(wins + 1, losses + 1) at a rate: proportional to rate^wins * (1 - rate)^losses,
/// scaled by (wins + losses + 1)! / (wins! losses!). Computed through logarithms so nothing overflows.
fn beta_density(wins: i64, losses: i64, rate: f64) -> f64 {
    if rate <= 0.0 {
        return if wins == 0 { (losses + 1) as f64 } else { 0.0 };
    }
    if rate >= 1.0 {
        return if losses == 0 { (wins + 1) as f64 } else { 0.0 };
    }
    let mut log_density = fmath::log((wins + losses + 1) as f64);
    for k in 1..=wins {
        // the binomial coefficient, one factor at a time
        log_density += fmath::log((losses + k) as f64) - fmath::log(k as f64);
    }
    log_density += wins as f64 * fmath::log(rate) + losses as f64 * fmath::log(1.0 - rate);
    fmath::exp(log_density)
}

/// The belief about one variant as a line across the plane, scaled so that its peak is at height 1.
fn curve(wins: i64, losses: i64) -> Vec<(f64, f64)> {
    let mut heights = Vec::new();
    let mut peak = 0.0;
    for k in 0..=SAMPLES {
        let height = beta_density(wins, losses, k as f64 / SAMPLES as f64);
        heights.push(height);
        if height > peak {
            peak = height;
        }
    }
    let mut points = Vec::new();
    for k in 0..=SAMPLES {
        points.push((k as f64 / SAMPLES as f64, heights[k as usize] / peak));
    }
    points
}

/// A rate as a whole number of percent, rounded to the nearest.
fn percent(rate: f64) -> i64 {
    (rate * 100.0 + 0.5) as i64
}

/// A non-negative number to one decimal place.
fn one_place(value: f64) -> String {
    let tenths = (value * 10.0 + 0.5) as i64;
    format!("{}.{}", tenths / 10, tenths % 10)
}

fn letter(variant: usize) -> String {
    ((b'A' + variant as u8) as char).to_string()
}

/// Variants of a page with unknown success rates, and what has been seen of each so far.
struct Experiment<'a> {
    rates: Vec<f64>,
    strategy: String,
    prng: &'a mut Prng,
    plane: &'a mut TracedPlane,
    wins: Vec<i64>,
    losses: Vec<i64>,
    shown: usize, // visitors so far
    traffic: TracedArray,
    markers: Vec<usize>, // one point per variant, moved to each draw
    draws: Vec<f64>,     // the latest draw for each variant
    winner: usize,       // the variant whose latest draw was highest
}

impl<'a> Experiment<'a> {
    fn new(
        rates: &[f64],
        strategy: &str,
        prng: &'a mut Prng,
        plane: &'a mut TracedPlane,
        t: &Tracer,
    ) -> Experiment<'a> {
        let traffic = t.array("traffic", vec![0; rates.len()]);
        let mut markers = Vec::new();
        for (variant, &rate) in rates.iter().enumerate() {
            let name = letter(variant);
            t.legend(STATES[variant], &format!("Variant {name}"));
            traffic.pointer(&name, variant);
            // The true rate, which the algorithm never sees. Each variant's dot sits a little higher.
            let label = format!("{} is really {}%", name, percent(rate));
            let truth = plane.add_with(rate, 1.1 + 0.1 * variant as f64, label.as_str(), "dot");
            plane.mark(truth, STATES[variant]);
            plane.path(&name, &curve(0, 0), false, STATES[variant]);
            if strategy == "thompson" {
                let marker = plane.add_with(0.5, 0.0, name.as_str(), "diamond");
                plane.mark(marker, STATES[variant]);
                markers.push(marker);
            }
        }
        Experiment {
            rates: rates.to_vec(),
            strategy: strategy.to_string(),
            prng,
            plane,
            wins: vec![0; rates.len()],
            losses: vec![0; rates.len()],
            shown: 0,
            traffic,
            markers,
            draws: vec![0.5; rates.len()],
            winner: 0,
        }
    }

    fn count(&self) -> usize {
        self.rates.len()
    }

    fn visitors_of(&self, variant: usize) -> i64 {
        self.wins[variant] + self.losses[variant]
    }

    /// Choose a variant, show it to one visitor and update the belief about it. Returns the variant.
    fn show_visitor(&mut self) -> usize {
        let variant = self.choose();
        let converted = self.prng.next_double() < self.rates[variant];
        self.shown += 1;
        if converted {
            self.wins[variant] += 1;
        } else {
            self.losses[variant] += 1;
        }
        self.traffic.set(variant, self.wins[variant] + self.losses[variant]);
        self.plane.path(&letter(variant), &curve(self.wins[variant], self.losses[variant]), false, STATES[variant]);
        variant
    }

    /// Bring the latest draws, the bars and the curves up to date, given the traffic the bars showed last.
    fn redraw(&mut self, drawn: &mut [i64]) {
        if self.strategy == "thompson" {
            for variant in 0..self.count() {
                self.plane.move_to(self.markers[variant], self.draws[variant], 0.0);
            }
            self.plane.probe(self.markers[self.winner]);
        }
        for variant in 0..self.count() {
            let visitors = self.wins[variant] + self.losses[variant];
            if visitors != drawn[variant] {
                drawn[variant] = visitors;
                self.traffic.set(variant, visitors);
                self.plane.path(
                    &letter(variant),
                    &curve(self.wins[variant], self.losses[variant]),
                    false,
                    STATES[variant],
                );
            }
        }
    }

    /// Thompson sampling draws a rate for every variant from its belief and takes the highest draw.
    /// The even split takes the variants in turn.
    fn choose(&mut self) -> usize {
        if self.strategy == "split" {
            return self.shown % self.count();
        }
        self.winner = 0;
        for variant in 0..self.count() {
            self.draws[variant] = beta_draw(self.wins[variant], self.losses[variant], self.prng);
            self.plane.move_to(self.markers[variant], self.draws[variant], 0.0);
            if self.draws[variant] > self.draws[self.winner] {
                self.winner = variant;
            }
        }
        self.plane.probe(self.markers[self.winner]);
        self.winner
    }
}

/// Show the page to `visitors` people. The first few are traced one by one; after that the picture is
/// brought up to date every `report_every` visitors. Regret is the conversions lost, in expectation,
/// against showing everyone the best variant. Returns how many visitors each variant got.
#[allow(clippy::too_many_arguments)]
fn run_test(
    rates: &[f64],
    strategy: &str,
    visitors: i64,
    shown_one_by_one: i64,
    report_every: i64,
    seed: u64,
    plane: &mut TracedPlane,
    t: &Tracer,
) -> Vec<i64> {
    let mut prng = Prng::new(seed);
    let mut experiment = Experiment::new(rates, strategy, &mut prng, plane, t);
    let count = rates.len();
    let name = if strategy == "split" { "even split" } else { "Thompson sampling" };
    let series: Vec<&str> = if strategy == "split" { vec!["even split"] } else { vec![name, "even split"] };
    let chart = t.plot("regret", &series, "visitors", "conversions lost");
    let mut best = 0;
    for variant in 1..count {
        if rates[variant] > rates[best] {
            best = variant;
        }
    }
    let mut regret = 0.0;
    let mut split_regret = 0.0; // what taking the variants in turn would have lost by now
    let mut drawn = vec![0; count];
    if shown_one_by_one == 0 {
        t.pause();
    }
    for visitor in 1..=visitors {
        if visitor <= shown_one_by_one {
            t.set("visitor", visitor);
        }
        let variant = experiment.show_visitor();
        regret += rates[best] - rates[variant];
        split_regret += rates[best] - rates[(visitor - 1) as usize % count];
        t.resume(); // if it was paused: what follows is recorded
        if visitor == shown_one_by_one && visitor < visitors {
            t.note(format!(
                "Later visitors are handled the same way. From here on the picture is brought up to date every {} \
                 visitors",
                report_every
            ));
            for (other, shown) in drawn.iter_mut().enumerate() {
                *shown = experiment.visitors_of(other);
            }
        }
        if visitor % report_every == 0 || visitor == visitors {
            if visitor > shown_one_by_one {
                t.set("visitor", visitor);
                experiment.redraw(&mut drawn);
            }
            chart.add(name, visitor, regret);
            if strategy != "split" {
                chart.add("even split", visitor, split_regret);
            }
        }
        if visitor >= shown_one_by_one && visitor < visitors {
            t.pause(); // the next visitor is handled, but not recorded step by step
        }
    }
    let share = percent(experiment.visitors_of(best) as f64 / visitors as f64);
    t.note(format!(
        "{}: the best variant, {}, was shown to {}% of the {} visitors. Conversions lost to the other variants, in \
         expectation: {}",
        name,
        letter(best),
        share,
        visitors,
        one_place(regret)
    ));
    (0..count).map(|variant| experiment.visitors_of(variant)).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("beliefs", &input["plane"]);
    let rates = input["rates"].as_f64_vec();
    run_test(
        &rates,
        input["strategy"].as_str(),
        input["visitors"].as_i64(),
        input["shown"].as_i64(),
        input["report_every"].as_i64(),
        input["seed"].as_u64(),
        &mut plane,
        t,
    );
}
