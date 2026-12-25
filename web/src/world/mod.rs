pub mod domain;
mod storage;

use std::io;
use std::path::Path;
use std::sync::Arc;
use std::time::Duration;

use serde::Serialize;
use serde_json::{Value, json};
use tokio::sync::{broadcast, mpsc, oneshot, watch};
use tokio::time::{self, Instant, MissedTickBehavior};

use domain::{Event, Play};
use storage::{Outcome, Save, Storage};

const PERIOD: Duration = Duration::from_millis(100);
const QUEUE: usize = 32;
const HISTORY: usize = 16;

pub struct World {
    commands: mpsc::Sender<Observation>,
    snapshot: watch::Receiver<Arc<Save>>,
    pub metrics: watch::Receiver<Metrics>,
    events: broadcast::Receiver<Update>,
    pub stop: watch::Receiver<bool>,
}

struct Observation {
    sequence: u64,
    play: Play,
    reply: oneshot::Sender<Value>,
}

#[derive(Clone, Debug, Serialize)]
struct Update {
    revision: u64,
    play: Play,
    event: Event,
}

#[derive(Default, Clone, Copy, Serialize)]
pub struct Metrics {
    ticks: u64,
    missed_ticks: u64,
    max_drift_us: u128,
}

struct Region {
    save: Arc<Save>,
    storage: Arc<Storage>,
    commands: mpsc::Receiver<Observation>,
    snapshot: watch::Sender<Arc<Save>>,
    metrics: watch::Sender<Metrics>,
    events: broadcast::Sender<Update>,
    stop: watch::Receiver<bool>,
}

impl World {
    pub fn open(
        directory: &Path,
        stop: watch::Receiver<bool>,
    ) -> io::Result<(Self, impl Future<Output = io::Result<()>> + use<>)> {
        let (storage, save) = Storage::open(directory)?;
        let (commands, inbox) = mpsc::channel(QUEUE);
        let save = Arc::new(save);
        let (snapshots, snapshot) = watch::channel(save.clone());
        let (samples, metrics) = watch::channel(Metrics::default());
        let (publish, events) = broadcast::channel(HISTORY);
        let region = Region {
            save,
            storage: Arc::new(storage),
            commands: inbox,
            snapshot: snapshots,
            metrics: samples,
            events: publish,
            stop: stop.clone(),
        };
        Ok((
            Self {
                commands,
                snapshot,
                metrics,
                events,
                stop,
            },
            region.run(),
        ))
    }

    pub fn subscribe(&self) -> Subscription {
        Subscription {
            events: self.events.resubscribe(),
            snapshot: self.snapshot.clone(),
            revision: 0,
        }
    }

    pub async fn observe(&self, sequence: u64, play: Play) -> Value {
        let (reply, result) = oneshot::channel();
        match self.commands.try_send(Observation { sequence, play, reply }) {
            Ok(()) => result.await.unwrap_or_else(|_| error("unavailable")),
            Err(mpsc::error::TrySendError::Full(_)) => error("busy"),
            Err(mpsc::error::TrySendError::Closed(_)) => error("unavailable"),
        }
    }
}

pub fn error(code: &'static str) -> Value {
    json!({"type":"error","code":code})
}

impl Region {
    async fn run(mut self) -> io::Result<()> {
        let mut pulse = time::interval_at(Instant::now() + PERIOD, PERIOD);
        pulse.set_missed_tick_behavior(MissedTickBehavior::Skip);
        loop {
            tokio::select! {
                biased;
                _ = self.stop.changed() => break,
                scheduled = pulse.tick() => self.metrics.send_modify(|metrics| {
                    let drift = scheduled.elapsed().as_micros();
                    metrics.ticks += 1;
                    metrics.max_drift_us = metrics.max_drift_us.max(drift);
                    metrics.missed_ticks += (drift / PERIOD.as_micros()) as u64;
                }),
                next = self.commands.recv() => match next {
                    Some(observation) => self.handle(observation).await?,
                    None => break,
                }
            }
        }
        self.commands.close();
        while let Some(observation) = self.commands.recv().await {
            self.handle(observation).await?;
        }
        Ok(())
    }

    async fn handle(&mut self, observation: Observation) -> io::Result<()> {
        let Observation { sequence, play, reply } = observation;
        let (revision, duplicate) = match self.save.observe(sequence, &play) {
            Err(code) => {
                let _ = reply.send(error(code));
                return Ok(());
            }
            Ok(Outcome::Duplicate(revision)) => (revision, true),
            Ok(Outcome::Accepted(next, event)) => {
                let storage = self.storage.clone();
                self.save = tokio::task::spawn_blocking(move || storage.commit(&next).map(|_| next)).await??;
                let revision = self.save.revision();
                self.snapshot.send_replace(self.save.clone());
                let _ = self.events.send(Update {
                    revision,
                    play: play.clone(),
                    event,
                });
                (revision, false)
            }
        };
        let _ = reply.send(json!({
            "type":"ack", "player":play.player(), "sequence":sequence, "revision":revision, "duplicate":duplicate
        }));
        Ok(())
    }
}

pub struct Subscription {
    events: broadcast::Receiver<Update>,
    snapshot: watch::Receiver<Arc<Save>>,
    revision: u64,
}

impl Subscription {
    pub fn sync(&mut self) -> Value {
        // Subscribe first so a racing commit is in the snapshot, the stream, or both.
        self.events = self.events.resubscribe();
        let latest = self.snapshot.borrow().clone();
        self.revision = latest.revision();
        latest.snapshot()
    }

    pub async fn receive(&mut self) -> Option<Value> {
        loop {
            match self.events.recv().await {
                Ok(update) if update.revision <= self.revision => continue,
                Ok(update) if update.revision == self.revision + 1 => {
                    self.revision = update.revision;
                    return Some(
                        json!({"type":"event", "revision":update.revision, "play":update.play, "event":update.event}),
                    );
                }
                Err(broadcast::error::RecvError::Closed) => return None,
                _ => return Some(self.sync()),
            }
        }
    }
}

#[cfg(test)]
mod tests;
