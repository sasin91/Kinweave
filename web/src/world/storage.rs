use std::fs::{self, File};
use std::io::{self, Error, ErrorKind, Write};
use std::path::{Path, PathBuf};
use std::sync::Arc;

use serde::{Deserialize, Serialize};
use serde_json::{Value, json};

use super::domain::{BasketAction, Creature, Event, Play, State};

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
            .position(|c| c.player == play.player())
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
        let event = match play {
            Play::Companion(play) => Event::Companion(next.state.apply(play)?),
            Play::Basket { action, .. } => Event::Basket {
                basket: next.state.advance_basket(*action)?,
            },
        };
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

        // The latest receipt per seat survives. Check that the missing steps can fit around those two receipts.
        let mut seats = [
            (a, a.basket_capacity(&self.state.creatures[0], &self.state)?),
            (b, b.basket_capacity(&self.state.creatures[1], &self.state)?),
        ];
        seats.sort_by_key(|(seat, _)| seat.revision);
        let [(early, early_capacity), (late, mut late_capacity)] = seats;
        let mut steps = self.state.basket.steps();
        if steps.len() as u64 > early_capacity + late_capacity {
            return Err("invalid_basket_stage");
        }
        if let Some(action) = late.basket_action() {
            steps = steps.strip_suffix(&[action]).ok_or("invalid_basket_stage")?;
            late_capacity -= 1;
        }
        if let Some(action) = early.basket_action() {
            let position = steps
                .iter()
                .position(|&step| step == action)
                .ok_or("invalid_basket_stage")?;
            let completed = position as u64 + 1;
            // After this receipt only the other seat can act, up to its own final receipt.
            let earlier_partner_plays = early.revision - early.sequence;
            let later_partner_plays = late.revision - early.revision - 1;
            if completed > early_capacity + earlier_partner_plays
                || steps.len() as u64 - completed > late_capacity.min(later_partner_plays)
            {
                return Err("invalid_basket_stage");
            }
        }
        Ok(())
    }
}

impl Progress {
    fn basket_action(&self) -> Option<BasketAction> {
        match self.last.as_ref()? {
            Play::Basket { action, .. } => Some(*action),
            Play::Companion(_) => None,
        }
    }

    fn basket_capacity(&self, creature: &Creature, state: &State) -> Result<u64, &'static str> {
        let Some(play) = &self.last else {
            return if self.revision == 0 && self.sequence == 0 && creature.bond == 0 {
                Ok(0)
            } else {
                Err("invalid_receipt")
            };
        };
        if self.sequence == 0 || self.sequence > self.revision || play.player() != creature.player {
            return Err("invalid_receipt");
        }

        // Every learned response needs a play. A final repeated response may need one more.
        let mut required = u64::from(creature.bond);
        match play {
            Play::Companion(play) => {
                if state.clone().apply(play)?.bond_changed {
                    return Err("missing_memory");
                }
                if creature.memories.last() != Some(&play.response) {
                    required += 1;
                }
            }
            Play::Basket { .. } if self.sequence <= required => return Err("invalid_basket_receipt"),
            Play::Basket { .. } => (),
        }
        self.sequence.checked_sub(required).ok_or("inconsistent_sequence")
    }
}
