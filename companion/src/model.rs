use serde::{Deserialize, Serialize};
use std::{
    collections::BTreeMap,
    fmt::Write,
    time::{SystemTime, UNIX_EPOCH},
};
pub const MAX: usize = 24;
pub fn now() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .as_millis() as u64
}
#[derive(Clone, Copy, Debug, Serialize, Deserialize, PartialEq)]
#[serde(rename_all = "lowercase")]
#[repr(u8)]
pub enum State {
    Working,
    Thinking,
    Reading,
    Testing,
    Waiting,
    Error,
    Done,
    Idle,
    Unknown,
}
impl State {
    fn active(self) -> bool {
        (self as u8) < 4
    }
    fn ended(self) -> bool {
        matches!(self, State::Done | State::Error)
    }
}
#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub enum Provider {
    Codex,
    Claude,
    Cursor,
    OpenCode,
    Custom,
}
#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
pub enum Op {
    Session,
    Turn,
    Files,
    Editing,
    Shell,
    Search,
    Tool,
    Permission,
    Task,
    Tests,
    Interrupted,
    Stale,
    Review,
    Model,
}
#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Event {
    pub provider: Provider,
    pub session: String,
    pub state: State,
    pub operation: Op,
    #[serde(default)]
    pub parent: String,
    #[serde(default)]
    pub project: String,
    #[serde(default)]
    pub time: u64,
    #[serde(default)]
    pub seq: u64,
    #[serde(default)]
    pub inferred: bool,
    #[serde(default)]
    pub tokens: Option<u32>,
    #[serde(default)]
    pub event_id: String,
}
#[derive(Serialize, Deserialize, Default, Clone)]
#[serde(default, deny_unknown_fields)]
pub struct Config {
    pub aliases: BTreeMap<String, String>,
    pub private: bool,
    pub port: Option<String>,
}
pub fn clean(s: &str) -> String {
    let name = s
        .trim_end_matches(['\\', '/'])
        .rsplit(['\\', '/'])
        .next()
        .unwrap_or("");
    let safe: String = name
        .chars()
        .take(32)
        .map(|c| {
            if c.is_ascii_alphanumeric() || "._- ".contains(c) {
                c
            } else {
                '?'
            }
        })
        .collect();
    if safe.trim().is_empty() || safe == "." || safe == ".." {
        "Private".into()
    } else {
        safe
    }
}
pub fn hash(s: &str) -> u64 {
    s.bytes()
        .fold(14695981039346656037u64, |v, b| {
            (v ^ u64::from(b)).wrapping_mul(1099511628211)
        })
        .max(1)
}
impl Event {
    fn key(&self, id: &str) -> u64 {
        hash(&format!("{:?}/{}", self.provider, id))
    }
}
#[derive(Default, Debug, Clone, Serialize, Deserialize)]
pub struct Stats {
    day: u64,
    pub sessions: [u32; 7],
    pub done: u32,
    pub failed: u32,
    pub active_ms: u64,
    pub tokens: Option<u32>,
}
impl Stats {
    fn rollover(&mut self, time: u64) {
        let d = time / 86400000;
        if d <= self.day {
            return;
        }
        let n = (d - self.day).min(7) as usize;
        self.sessions.rotate_left(n);
        self.sessions[7 - n..].fill(0);
        self.day = d;
        self.done = 0;
        self.failed = 0;
        self.active_ms = 0;
        self.tokens = None;
    }
}
pub struct Session {
    pub id: u64,
    parent: u64,
    alias: String,
    start: u64,
    last: u64,
    pub event: Event,
    seq: u64,
    recent: Vec<u64>,
    nick: usize,
}
struct Retired {
    id: u64,
    last: u64,
    seq: u64,
    tokens: Option<u32>,
    recent: Vec<u64>,
}
impl Retired {
    fn push(history: &mut Vec<Self>, s: &Session) {
        if history.len() >= 256 {
            history.remove(0);
        }
        history.push(Self {
            id: s.id,
            last: s.last,
            seq: s.seq,
            tokens: s.event.tokens,
            recent: s.recent.clone(),
        });
    }
}
#[derive(Default)]
pub struct Engine {
    pub items: Vec<Session>,
    pub stats: Stats,
    pub config: Config,
    clock: u64,
    seen: Vec<u64>,
    day: u64,
    retired: Vec<Retired>,
}
impl Engine {
    pub fn reconfigure(&mut self, cfg: Config) {
        for item in &mut self.items {
            let p = &item.event.project;
            item.alias = if cfg.private {
                "Private".into()
            } else {
                clean(cfg.aliases.get(p).unwrap_or(p))
            };
        }
        self.config = cfg;
    }
    pub fn advance(&mut self, t: u64) {
        self.stats.rollover(t);
        if self.day != self.stats.day {
            self.day = self.stats.day;
            self.seen.clear();
        }
        let elapsed = t.saturating_sub(self.clock);
        let interval_start = self.clock.max(t - t % 86_400_000);
        self.clock = t;
        for s in &mut self.items {
            let idle = t.saturating_sub(s.last);
            if s.event.state.active() {
                if elapsed <= 5000 {
                    let interval_end = t.min(s.last.saturating_add(120_000));
                    self.stats.active_ms = self
                        .stats
                        .active_ms
                        .saturating_add(interval_end.saturating_sub(interval_start));
                }
                if idle >= 120000 || elapsed > 30000 {
                    s.event.state = State::Unknown;
                    s.event.inferred = true;
                    s.event.operation = Op::Stale;
                }
            }
            if s.event.state == State::Waiting && idle >= 900000 {
                s.event.state = State::Unknown;
                s.event.inferred = true;
                s.event.operation = Op::Stale;
            }
        }
        let retired = &mut self.retired;
        self.items.retain(|s| {
            let keep = t.saturating_sub(s.last)
                < match s.event.state {
                    State::Done => 45000,
                    State::Error => 300000,
                    _ => 1800000,
                };
            if !keep {
                Retired::push(retired, s);
            }
            keep
        });
    }
    pub fn accept(&mut self, mut e: Event, t: u64) -> bool {
        self.advance(t);
        if e.session.is_empty()
            || e.session.len() > 192
            || e.parent.len() > 192
            || e.parent == e.session
            || e.event_id.len() > 192
            || e.project.len() > 256
        {
            return false;
        }
        if e.time == 0 {
            e.time = t;
        }
        if e.time > t.saturating_add(3000) || t.saturating_sub(e.time) > 300000 {
            return false;
        }
        let id = e.key(&e.session);
        let parent = if e.parent.is_empty() {
            0
        } else {
            e.key(&e.parent)
        };
        let stamp = if e.event_id.is_empty() {
            0
        } else {
            hash(&e.event_id)
        };
        let mut delta = e.tokens;
        let alias = if self.config.private {
            "Private".into()
        } else {
            clean(self.config.aliases.get(&e.project).unwrap_or(&e.project))
        };
        if let Some(s) = self.items.iter_mut().find(|s| s.id == id) {
            // Codex runs command hooks asynchronously. SessionStart can arrive
            // after UserPromptSubmit or even Stop for the very same thread.
            // It carries no evidence that existing work has become idle.
            if e.provider == Provider::Codex && e.operation == Op::Session && e.state == State::Idle
            {
                return false;
            }
            if e.time < s.last
                || (e.seq != 0 && e.seq <= s.seq)
                || (stamp != 0 && s.recent.contains(&stamp))
            {
                return false;
            }
            // Background job metadata is a relationship, not fresh activity.
            if e.provider == Provider::OpenCode
                && e.state == State::Unknown
                && e.operation == Op::Task
                && parent != 0
            {
                if s.parent == parent {
                    return false;
                }
                s.parent = parent;
                return true;
            }
            let starts_turn = matches!(e.operation, Op::Turn | Op::Session | Op::Task)
                || (e.provider == Provider::Cursor && e.state == State::Thinking);
            if s.event.state.ended() && (e.state.ended() || !starts_turn) {
                return false;
            }
            if e.time == s.last
                && e.seq == 0
                && stamp == 0
                && e.tokens.is_none_or(|n| n <= s.event.tokens.unwrap_or(0))
                && e.inferred == s.event.inferred
                && e.state == s.event.state
                && e.operation == s.event.operation
            {
                return false;
            }
            if e.seq > 0 {
                s.seq = e.seq;
            }
            if stamp != 0 {
                if s.recent.len() >= 16 {
                    s.recent.remove(0);
                }
                s.recent.push(stamp)
            }
            if parent != 0 {
                s.parent = parent
            }
            if !e.project.is_empty() {
                s.alias = alias
            } else {
                e.project = s.event.project.clone();
            }
            if let Some(old) = s.event.tokens {
                delta = e.tokens.map(|v| v.saturating_sub(old));
                e.tokens = Some(e.tokens.unwrap_or(old).max(old));
            }
            s.last = e.time;
            s.event = e.clone();
        } else {
            let mut recent = Vec::new();
            let mut seq = e.seq;
            let old_index = self.retired.iter().rposition(|r| r.id == id);
            if let Some(index) = old_index {
                let prior = &self.retired[index];
                if e.time < prior.last
                    || (e.time == prior.last && e.seq == 0)
                    || (e.seq > 0 && e.seq <= prior.seq)
                    || (stamp != 0 && prior.recent.contains(&stamp))
                    || (e.provider == Provider::OpenCode
                        && e.state == State::Unknown
                        && e.operation == Op::Task)
                {
                    return false;
                }
                if let Some(prev) = prior.tokens {
                    delta = e.tokens.map(|v| v.saturating_sub(prev));
                    e.tokens = Some(e.tokens.unwrap_or(prev).max(prev));
                }
                recent = prior.recent.clone();
                seq = seq.max(prior.seq);
            }
            let victim = if self.items.len() == MAX {
                let candidate = self
                    .items
                    .iter()
                    .enumerate()
                    .filter_map(|(i, s)| {
                        let priority = match s.event.state {
                            State::Done | State::Unknown => 0,
                            State::Error => 1,
                            State::Idle if e.state.active() || e.state == State::Waiting => 2,
                            _ => return None,
                        };
                        Some((priority, s.last, i))
                    })
                    .min();
                let Some((_, _, i)) = candidate else {
                    return false;
                };
                Some(i)
            } else {
                None
            };
            if let Some(index) = old_index {
                self.retired.remove(index);
            }
            if let Some(i) = victim {
                let s = self.items.remove(i);
                Retired::push(&mut self.retired, &s);
            }
            if stamp != 0 {
                if recent.len() >= 16 {
                    recent.remove(0);
                }
                recent.push(stamp);
            }
            if !self.seen.contains(&id) {
                if self.seen.len() >= 4096 {
                    self.seen.remove(0);
                }
                self.seen.push(id);
                self.stats.sessions[6] = self.stats.sessions[6].saturating_add(1);
            }
            let mut nick = id as usize % 24;
            while self.items.iter().any(|s| s.nick == nick) {
                nick = (nick + 1) % 24;
            }
            self.items.push(Session {
                id,
                parent,
                alias,
                start: e.time,
                last: e.time,
                seq,
                recent,
                nick,
                event: e.clone(),
            });
        }
        if let Some(v) = delta {
            self.stats.tokens = Some(self.stats.tokens.unwrap_or(0).saturating_add(v));
        }
        if !e.inferred {
            match e.state {
                State::Done => self.stats.done = self.stats.done.saturating_add(1),
                State::Error => self.stats.failed = self.stats.failed.saturating_add(1),
                _ => {}
            }
        }
        true
    }
    pub fn snapshot(&self, seq: u32, t: u64) -> String {
        const NAMES: [&str; 24] = [
            "Pip", "Rue", "Mochi", "Leo", "Sage", "Kit", "Dot", "Ash", "Gus", "Mira", "Ori",
            "Fenn", "Jun", "Ada", "Ivy", "Bo", "Ben", "Joy", "Sky", "Wren", "Eli", "Adae", "Eve",
            "Al",
        ];
        let s = &self.stats;
        let mut out = format!(
            "PID1|BEGIN|{seq}|{}|{}|{}|{}|{}|{}|{}",
            self.items.len(),
            s.sessions[6],
            s.done,
            s.failed,
            (s.active_ms / 1000).min(u32::MAX as u64),
            s.tokens.unwrap_or(0),
            u8::from(s.tokens.is_some())
        );
        for n in s.sessions {
            write!(out, "|{n}").unwrap();
        }
        out.push('\n');
        for i in &self.items {
            let e = &i.event;
            let end = if e.state.ended() { i.last } else { t };
            writeln!(
                out,
                "PID1|A|{:016x}|{:016x}|{:?}|{}|{}|{}|{:?}|{}|{}|{}",
                i.id,
                i.parent,
                e.provider,
                NAMES[i.nick],
                i.alias,
                e.state as u8,
                e.operation,
                (end.saturating_sub(i.start) / 1000).min(u64::from(u32::MAX)),
                (t.saturating_sub(i.last) / 1000).min(u64::from(u32::MAX)),
                u8::from(e.inferred)
            )
            .unwrap();
        }
        writeln!(out, "PID1|END|{seq}").unwrap();
        out
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    fn event(i: u64) -> Event {
        Event {
            provider: Provider::Custom,
            session: i.to_string(),
            project: "秘密/δelta|src".into(),
            parent: String::new(),
            operation: Op::Turn,
            state: State::Working,
            seq: 1,
            time: 0,
            inferred: false,
            tokens: None,
            event_id: String::new(),
        }
    }
    #[test]
    fn late_codex_start_does_not_hide_work_or_reopen_a_finished_turn() {
        let mut engine = Engine::default();
        let mut prompt = event(1);
        prompt.provider = Provider::Codex;
        prompt.state = State::Thinking;
        prompt.seq = 0;
        let mut start = prompt.clone();
        start.operation = Op::Session;
        start.state = State::Idle;
        assert!(engine.accept(prompt.clone(), 10));
        assert!(!engine.accept(start.clone(), 100));
        assert_eq!(engine.items[0].event.state, State::Thinking);
        assert_eq!(engine.items[0].last, 10);
        let mut stop = prompt.clone();
        stop.state = State::Done;
        assert!(engine.accept(stop, 110));
        assert!(!engine.accept(start, 130));
        assert_eq!(engine.items[0].event.state, State::Done);
        assert!(engine.accept(prompt, 140));
        assert_eq!(engine.stats.done, 1);
    }
    #[test]
    fn bounded_concurrency() {
        let mut e = Engine::default();
        for n in 0..50 {
            assert_eq!(e.accept(event(n), 1), n < 24)
        }
        let s = e.snapshot(1, 20);
        assert_eq!(s.lines().count(), 26);
        assert!(!s.contains("秘密"));
        assert!(s.contains("?elta?src"));
        assert!(s.lines().all(|l| l.len() <= 240));
        assert_eq!(clean(&"x".repeat(500)).len(), 32);
    }
    #[test]
    fn dedup_and_missing() {
        let mut e = Engine::default();
        let mut a = event(1);
        assert!(e.accept(a.clone(), 100));
        assert!(!e.accept(a.clone(), 101));
        e.advance(120200);
        assert_eq!(e.items[0].event.state, State::Unknown);
        a.seq = 2;
        a.state = State::Done;
        a.tokens = Some(10);
        assert!(e.accept(a.clone(), 120400));
        a.seq = 3;
        assert!(!e.accept(a.clone(), 120500));
        a.time = 10;
        a.state = State::Working;
        assert!(!e.accept(a, 120600));
        assert_eq!(e.stats.done, 1);
        assert_eq!(e.stats.tokens, Some(10));
        e.advance(200000);
        assert!(e.items.is_empty());
    }
    #[test]
    fn token_and_terminal_replay() {
        let mut e = Engine::default();
        let mut a = event(1);
        a.tokens = Some(100);
        a.state = State::Done;
        a.event_id = "first".into();
        assert!(e.accept(a.clone(), 1));
        e.advance(49000);
        a.seq = 2;
        assert!(!e.accept(a.clone(), 50000));
        a.tokens = Some(122);
        a.event_id = "second".into();
        assert!(e.accept(a, 52000));
        assert_eq!(e.stats.tokens, Some(122));
        assert_eq!(e.stats.done, 2);
        e.advance(86400001);
        assert_eq!(e.stats.sessions[5], 1);
        assert_eq!(e.stats.done, 0);
    }
    #[test]
    fn four_days_of_session_churn_stay_bounded() {
        let mut engine = Engine::default();
        for i in 0..86400u64 {
            let t = i * 4000 + 1;
            let mut e = event(i);
            assert!(engine.accept(e.clone(), t));
            e.state = State::Done;
            e.seq += 1;
            assert!(engine.accept(e, t + 1500));
            assert!(engine.items.len() <= MAX);
            assert!(engine.seen.len() <= 4096 && engine.retired.len() <= 256);
            if i % 600 == 0 {
                let wire = engine.snapshot(1, t + 1600);
                assert!(wire.len() < 6144);
            }
        }
        assert_eq!(engine.stats.sessions, [0, 0, 0, 21600, 21600, 21600, 21600]);
        assert_eq!(engine.stats.done, 21600);
        assert_eq!(engine.stats.active_ms, 21600 * 1500);
    }
    #[test]
    fn aliases_and_runtime() {
        let mut e = Engine::default();
        e.config.aliases.insert(event(1).project, "gift".into());
        e.accept(event(1), 100);
        e.advance(1100);
        assert!(e.snapshot(1, 1100).contains("gift"));
        assert_eq!(e.stats.active_ms, 1000);
    }

    #[test]
    fn midnight_and_staleness_cutoffs() {
        let mut engine = Engine::default();
        assert!(engine.accept(event(1), 86_399_000));
        engine.advance(86_401_000);
        assert_eq!(engine.stats.active_ms, 1000);
        let mut engine = Engine::default();
        for n in 1..=2 {
            assert!(engine.accept(event(n), 10));
        }
        for k in 1..=41 {
            engine.advance(10 + 2950 * k);
        }
        assert_eq!(engine.stats.active_ms, 240_000);
    }
    #[test]
    fn retirement_preserves_replay_window() {
        let mut engine = Engine::default();
        let mut a = event(3);
        a.seq = 0;
        a.event_id = "prompt".into();
        assert!(engine.accept(a.clone(), 10));
        let mut done = a.clone();
        done.event_id = "stop".into();
        done.state = State::Done;
        assert!(engine.accept(done, 20));
        engine.advance(50_000);
        assert!(!engine.accept(a, 51_000));
        assert!(engine.items.is_empty());
    }
    #[test]
    fn idle_sessions_do_not_lock_out_live_work() {
        let mut engine = Engine::default();
        for n in 0..MAX as u64 {
            let mut a = event(n);
            a.state = State::Idle;
            assert!(engine.accept(a, 1));
        }
        assert!(engine.accept(event(99), 2));
        assert_eq!(engine.items.len(), MAX);
    }
    #[test]
    fn child_link_does_not_override_observed_work() {
        let mut engine = Engine::default();
        let mut a = event(1);
        a.provider = Provider::OpenCode;
        assert!(engine.accept(a.clone(), 100));
        a.parent = "parent".into();
        a.state = State::Unknown;
        a.operation = Op::Task;
        a.seq = 0;
        assert!(engine.accept(a, 200));
        let s = &engine.items[0];
        assert_ne!(s.parent, 0);
        assert_eq!(s.event.state, State::Working);
        assert_eq!(s.last, 100);
    }
    #[test]
    fn retired_sessions_always_bounded() {
        let mut engine = Engine::default();
        for i in 0..350 {
            let mut e = event(i);
            e.state = State::Done;
            assert!(engine.accept(e, i + 1));
            assert!(engine.retired.len() <= 256);
        }
    }
}
