use std::fs::{self, File};
use std::io::{self, Error, ErrorKind, Write};
use std::path::{Path, PathBuf};
use std::sync::Arc;

use serde::{Deserialize, Serialize};
use serde_json::{Value, json};

use super::domain::{Event, Play, State};

pub struct Storage {
    directory: PathBuf,
    lock: File,
}

#[derive(Clone, Debug, Default, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Save {
    revision: u64,
    state: State,
    players: [Progress; 2],
}

#[derive(Clone, Debug, Default, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
struct Progress {
    sequence: u64,
    revision: u64,
    last: Option<Play>,
}

pub enum Outcome {
    Accepted(Arc<Save>, Event),
    Duplicate(u64),
}

impl Storage {
    pub fn open(directory: &Path) -> io::Result<(Self, Save)> {
        fs::create_dir_all(directory)?;
        let lock = File::open(directory)?;
        lock.try_lock()
            .map_err(|e| Error::other(format!("cannot lock {}: {e}", directory.display())))?;
        let storage = Self {
            directory: directory.into(),
            lock,
        };
        let save = match fs::read(directory.join("reedwake-v1.json")) {
            Ok(bytes) => serde_json::from_slice::<Save>(&bytes)?,
            Err(e) if e.kind() == ErrorKind::NotFound => Save::default(),
            Err(e) => return Err(e),
        };
        save.validate().map_err(|e| Error::new(ErrorKind::InvalidData, e))?;
        Ok((storage, save))
    }

    pub fn commit(&self, save: &Save) -> io::Result<()> {
        let temp = self.directory.join("reedwake-v1.tmp");
        if let Err(error) = fs::remove_file(&temp)
            && error.kind() != ErrorKind::NotFound
        {
            return Err(error);
        }
        let mut file = File::create_new(&temp)?;
        file.write_all(&serde_json::to_vec(save)?)?;
        file.sync_all()?;
        fs::rename(temp, self.directory.join("reedwake-v1.json"))?;
        self.lock.sync_all()
    }
}

impl Save {
    pub fn snapshot(&self) -> Value {
        json!({
            "type":"snapshot", "world":"kinweave", "region":"reedwake",
            "revision":self.revision, "state":self.state,
            "next":{"p1":self.players[0].sequence + 1, "p2":self.players[1].sequence + 1}
        })
    }

    pub fn revision(&self) -> u64 {
        self.revision
    }

    pub fn observe(&self, sequence: u64, play: &Play) -> Result<Outcome, &'static str> {
        let index = self
            .state
            .creatures
            .iter()
            .position(|c| c.player == play.player)
            .ok_or("unknown_player")?;
        let previous = &self.players[index];
        if sequence == 0 || sequence < previous.sequence {
            return Err("stale_sequence");
        }
        if sequence == previous.sequence {
            return if previous.last.as_ref() == Some(play) {
                Ok(Outcome::Duplicate(previous.revision))
            } else {
                Err("sequence_conflict")
            };
        }
        if sequence != previous.sequence + 1 {
            return Err("sequence_gap");
        }

        let mut next = self.clone();
        let event = next.state.apply(play)?;
        next.revision = self
            .revision
            .checked_add(1)
            .filter(|n| *n < u64::MAX)
            .ok_or("world_full")?;
        next.players[index] = Progress {
            sequence,
            revision: next.revision,
            last: Some(play.clone()),
        };
        Ok(Outcome::Accepted(Arc::new(next), event))
    }

    fn validate(&self) -> Result<(), &'static str> {
        self.state.validate()?;
        let [a, b] = &self.players;
        if a.sequence.checked_add(b.sequence) != Some(self.revision)
            || self.revision == u64::MAX
            || a.revision.max(b.revision) != self.revision
            || (self.revision > 0 && a.revision == b.revision)
        {
            return Err("inconsistent_revision");
        }
        for (creature, progress) in self.state.creatures.iter().zip(&self.players) {
            if progress.sequence < u64::from(creature.bond) || progress.sequence > progress.revision {
                return Err("inconsistent_sequence");
            }
            match &progress.last {
                None if progress.revision == 0 => (),
                Some(play) if progress.sequence > 0 && play.player == creature.player => {
                    let mut state = self.state.clone();
                    if state.apply(play)?.bond_changed
                        || (progress.sequence == u64::from(creature.bond)
                            && creature.memories.last() != Some(&play.response))
                    {
                        return Err("missing_memory");
                    }
                }
                _ => return Err("invalid_receipt"),
            }
        }
        Ok(())
    }
}
