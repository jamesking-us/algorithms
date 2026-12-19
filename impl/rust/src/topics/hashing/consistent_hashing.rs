//! Consistent hashing: servers and keys are hashed onto the same ring, and a key belongs to
//! the first server at or after it. When a server joins or leaves, only the keys next to it move.

use algoviz::prelude::*;

const RING: i64 = 64; // positions on the ring, numbered clockwise from the top
const RADIUS: f64 = 0.8; // of the ring as it is drawn

/// A 32-bit number computed from every letter of the name, then scrambled.
///
/// Without the scrambling, names that differ in one letter would land side by side.
fn hash_of(name: &str) -> u32 {
    let mut h: u32 = 0;
    for &letter in name.as_bytes() {
        h = h.wrapping_mul(37).wrapping_add(letter as u32); // wrapping arithmetic keeps 32 bits
    }
    h ^= h >> 16;
    h = h.wrapping_mul(0x85EB_CA6B);
    h ^= h >> 13;
    h = h.wrapping_mul(0xC2B2_AE35);
    h ^= h >> 16;
    h
}

/// Where a name falls on the ring.
fn position_of(name: &str) -> i64 {
    (hash_of(name) % RING as u32) as i64
}

/// Whether a ring position lies after `before` and at or before `upto`, going clockwise.
fn in_arc(position: i64, before: i64, upto: i64) -> bool {
    if before < upto {
        return before < position && position <= upto;
    }
    position > before || position <= upto // the arc passes the top of the ring
}

/// The place on the circle of a ring position: 0 at the top, going clockwise.
fn at(position: i64) -> (f64, f64) {
    let angle = 2.0 * fmath::PI * position as f64 / RING as f64;
    (RADIUS * fmath::sin(angle), RADIUS * fmath::cos(angle))
}

/// The stretch of the ring from one position clockwise to another.
fn arc(mut before: i64, position: i64) -> Vec<(f64, f64)> {
    let mut stretch = vec![at(before)];
    while before != position {
        before = (before + 1) % RING;
        stretch.push(at(before));
    }
    stretch
}

/// Servers on a ring, each at `replicas` points, and the keys each one holds.
///
/// `points` holds the ring positions of the server points in increasing order, and
/// `owner[i]` is the number of the server whose point is at `points[i]`.
struct HashRing {
    t: Tracer,
    names: Vec<String>, // every server that may ever join: its number is its place in this list
    replicas: usize,
    circle: TracedPlane,
    points: TracedArray,
    load: TracedGrid,
    size: usize, // server points on the ring
    owner: Vec<usize>,
    dot: Vec<usize>,  // dot[i] is the mark on the circle for points[i]
    taken: Vec<bool>, // ring positions that hold a server point
    joined: Vec<bool>,
    servers: usize,
    keys: Vec<String>, // every key stored, in order of arrival
    key_position: Vec<i64>,
    key_dot: Vec<usize>,
    held: Vec<Vec<usize>>, // held[s]: the keys server s holds, as numbers into `keys`
}

impl HashRing {
    fn new(t: &Tracer, names: Vec<String>, replicas: usize) -> HashRing {
        let spec = Json::parse(r#"{"x_min": -1, "x_max": 1, "y_min": -1, "y_max": 1}"#).unwrap();
        let count = names.len();
        let circle = t.plane("circle", &spec);
        let points = t.array("points", vec![0; replicas * count]);
        let load = t.table("load", &["keys"], &names);
        let ring: Vec<(f64, f64)> = (0..RING).map(at).collect();
        circle.path("ring", &ring, true, None);
        points.extent(0, points.size());
        HashRing {
            t: t.clone(),
            names,
            replicas,
            circle,
            points,
            load,
            size: 0,
            owner: Vec::new(),
            dot: Vec::new(),
            taken: vec![false; RING as usize],
            joined: vec![false; count],
            servers: 0,
            keys: Vec::new(),
            key_position: Vec::new(),
            key_dot: Vec::new(),
            held: vec![Vec::new(); count],
        }
    }

    /// The number of the server a key belongs to. There must be a server on the ring.
    fn locate(&mut self, key: &str) -> usize {
        let position = position_of(key);
        self.t.set("hash", format!("{key} -> {position}"));
        self.owner[self.successor(position)]
    }

    /// Store a key on the server it belongs to, and return that server's number.
    fn put(&mut self, key: &str) -> usize {
        if self.keys.iter().any(|stored| stored == key) {
            return self.locate(key); // stored already: it is where a lookup finds it
        }
        let position = position_of(key);
        self.t.set("hash", format!("{key} -> {position}"));
        let (x, y) = at(position);
        let dot = self.circle.add_with(x, y, key, "dot");
        let i = self.successor(position);
        let server = self.owner[i];
        self.circle.pair(dot, self.dot[i]);
        self.circle.group(dot, server);
        self.keys.push(key.to_string());
        self.key_position.push(position);
        self.key_dot.push(dot);
        self.held[server].push(self.keys.len() - 1);
        self.load.set(0, server, self.held[server].len());
        server
    }

    /// Find the server a key belongs to, as a client would.
    fn lookup(&mut self, key: &str) -> usize {
        let server = self.locate(key);
        self.t.note(format!(
            "{key} is at {}: the first server point at or after it belongs to {}",
            position_of(key),
            self.names[server]
        ));
        server
    }

    /// Put a server on the ring. Returns how many keys moved to it.
    fn join(&mut self, server: usize) -> usize {
        if self.joined[server] {
            return 0;
        }
        self.joined[server] = true;
        self.servers += 1;
        self.load.set(0, server, 0);
        let mut moved = 0;
        for replica in 1..=self.replicas {
            let point = format!("{}_{replica}", self.names[server]);
            let mut position = position_of(&point);
            while self.taken[position as usize] {
                position = (position + 1) % RING; // that position has a server point already: take the next
            }
            self.taken[position as usize] = true;
            self.t.set("hash", format!("{point} -> {position}"));
            let i = self.insert(position, server);
            moved += self.take_over(i);
        }
        moved
    }

    /// Take a server off the ring. Its keys go to whichever server now follows them. Returns how many.
    fn leave(&mut self, server: usize) -> usize {
        if !self.joined[server] || self.servers == 1 {
            return 0;
        }
        self.joined[server] = false;
        self.servers -= 1;
        let mut i = 0;
        while i < self.size {
            if self.owner[i] == server {
                self.remove(i);
            } else {
                i += 1;
            }
        }
        let orphans = std::mem::take(&mut self.held[server]);
        self.load.set(0, server, 0);
        if !orphans.is_empty() {
            self.t.note(format!(
                "{} has left: each of its keys goes on round the ring to the next server point",
                self.names[server]
            ));
        }
        for &k in &orphans {
            let i = self.successor(self.key_position[k]);
            let heir = self.owner[i];
            self.circle.pair(self.key_dot[k], self.dot[i]);
            self.circle.group(self.key_dot[k], heir);
            self.held[heir].push(k);
            self.load.set(0, heir, self.held[heir].len());
        }
        orphans.len()
    }

    /// How many of the keys would change server under `hash mod servers` when the number of servers changes.
    fn moved_by_modulo(&self, before: usize, after: usize) -> usize {
        self.keys
            .iter()
            .filter(|key| {
                let h = hash_of(key);
                h % before as u32 != h % after as u32
            })
            .count()
    }

    /// Binary search for the first server point at or after a position, wrapping round to the first of all.
    fn successor(&self, position: i64) -> usize {
        let mut lo = 0;
        let mut hi = self.size;
        while lo < hi {
            let mid = (lo + hi) / 2;
            if self.points.get(mid) < position {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if lo == self.size {
            lo = 0; // past the last point: carry on round to the first
        }
        self.points.pointer("found", lo);
        lo
    }

    /// Add a server point, keeping the points in order. Returns where it went.
    fn insert(&mut self, position: i64, server: usize) -> usize {
        let mut i = self.size;
        while i > 0 && self.points.peek(i - 1) > position {
            let later = self.points.peek(i - 1);
            self.points.set(i, later); // shift the later points up to make room
            i -= 1;
        }
        self.points.set(i, position);
        self.size += 1;
        let (x, y) = at(position);
        let dot = self.circle.add_with(x, y, self.names[server].as_str(), "diamond");
        self.circle.group(dot, server);
        self.owner.insert(i, server);
        self.dot.insert(i, dot);
        i
    }

    /// Move to the new point at `points[i]` the keys between the point before it and itself.
    fn take_over(&mut self, i: usize) -> usize {
        if self.size == 1 {
            return 0;
        }
        let server = self.owner[i];
        let after = self.owner[(i + 1) % self.size]; // until now these keys went on to the next point
        if after == server {
            return 0;
        }
        let before = self.points.peek((i + self.size - 1) % self.size);
        let position = self.points.peek(i);
        let (moving, staying): (Vec<usize>, Vec<usize>) =
            self.held[after].iter().partition(|&&k| in_arc(self.key_position[k], before, position));
        if moving.is_empty() {
            return 0;
        }
        self.circle.path("arc", &arc(before, position), false, "active");
        let listed: Vec<&str> = moving.iter().map(|&k| self.keys[k].as_str()).collect();
        self.t.note(format!(
            "{} takes the keys after {before} up to {position} from {}: {}",
            self.names[server],
            self.names[after],
            listed.join(", ")
        ));
        for &k in &moving {
            self.circle.group(self.key_dot[k], server);
            self.held[server].push(k);
        }
        self.held[after] = staying;
        self.load.set(0, after, self.held[after].len());
        self.load.set(0, server, self.held[server].len());
        self.circle.path("arc", &[], false, None);
        moving.len()
    }

    /// Take the server point at `points[i]` off the ring and close the gap.
    fn remove(&mut self, i: usize) {
        self.taken[self.points.peek(i) as usize] = false;
        self.circle.remove(self.dot[i]);
        for j in i..self.size - 1 {
            let next = self.points.peek(j + 1);
            self.points.set(j, next);
        }
        self.size -= 1;
        self.points.extent(self.size, self.points.size());
        self.owner.remove(i);
        self.dot.remove(i);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let names = input["servers"].as_string_vec();
    let mut ring = HashRing::new(t, names.clone(), input["replicas"].as_usize());
    let number = |what: &str| names.iter().position(|name| name == what).unwrap_or(names.len());
    for operation in input["operations"].as_array() {
        let name = operation[0].as_str();
        let what = operation[1].as_str();
        if name == "join" {
            let servers = ring.servers;
            let moved = ring.join(number(what));
            if servers > 0 && ring.servers > servers && !ring.keys.is_empty() {
                let modulo = ring.moved_by_modulo(servers, servers + 1);
                t.note(format!(
                    "{moved} of {} keys moved to {what}. Under hash mod servers, going from {servers} to {} would move {modulo} of them",
                    ring.keys.len(),
                    servers + 1
                ));
            }
        } else if name == "leave" {
            let servers = ring.servers;
            let moved = ring.leave(number(what));
            if ring.servers < servers && !ring.keys.is_empty() {
                let modulo = ring.moved_by_modulo(servers, servers - 1);
                t.note(format!(
                    "{moved} of {} keys moved off {what}. Under hash mod servers, going from {servers} to {} would move {modulo} of them",
                    ring.keys.len(),
                    servers - 1
                ));
            }
        } else if name == "put" && ring.servers > 0 {
            ring.put(what);
        } else if name == "lookup" && ring.servers > 0 {
            ring.lookup(what);
        }
    }
}
