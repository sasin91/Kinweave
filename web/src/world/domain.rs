use serde::{Deserialize, Serialize};

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct State {
    pub creatures: [Creature; 2],
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Creature {
    pub id: String,
    pub player: String,
    pub personality: Personality,
    pub agility: u8,
    pub bond: u8,
    pub memories: Vec<Response>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Personality {
    Playful,
    Curious,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Play {
    pub player: String,
    pub creature: String,
    pub action: Action,
    pub response: Response,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Action {
    Throw,
    Kick,
    Retrieve,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Response {
    Ignore,
    Chase,
    Nudge,
    Inspect,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct Event {
    pub bond: u8,
    pub bond_changed: bool,
}

impl Default for State {
    fn default() -> Self {
        Self {
            creatures: [
                Creature::new("pip", "p1", Personality::Playful, 8),
                Creature::new("moss", "p2", Personality::Curious, 5),
            ],
        }
    }
}

impl State {
    pub fn apply(&mut self, play: &Play) -> Result<Event, &'static str> {
        let creature = self
            .creatures
            .iter_mut()
            .find(|c| c.player == play.player)
            .ok_or("unknown_player")?;
        if creature.id != play.creature {
            return Err("wrong_creature");
        }

        match (play.action, play.response) {
            (_, Response::Ignore)
            | (Action::Throw | Action::Kick, Response::Chase)
            | (Action::Retrieve, Response::Nudge | Response::Inspect) => creature.remember(play.response),
            _ => Err("invalid_response"),
        }
    }

    pub fn validate(&self) -> Result<(), &'static str> {
        // Rebuild each bond in memory order so recovery enforces the same learning rules as live play.
        for (saved, mut expected) in self.creatures.iter().zip(Self::default().creatures) {
            for &response in &saved.memories {
                expected.remember(response)?;
            }
            if saved != &expected {
                return Err("invalid_creature");
            }
        }
        Ok(())
    }
}

impl Creature {
    fn new(id: &str, player: &str, personality: Personality, agility: u8) -> Self {
        Self {
            id: id.into(),
            player: player.into(),
            personality,
            agility,
            bond: 0,
            memories: Vec::new(),
        }
    }

    fn remember(&mut self, response: Response) -> Result<Event, &'static str> {
        let willing = match (self.personality, response) {
            (_, Response::Ignore) => false,
            (Personality::Playful, Response::Chase | Response::Nudge) => true,
            (Personality::Curious, Response::Inspect) => true,
            (Personality::Curious, Response::Chase) if self.memories.contains(&Response::Inspect) => true,
            _ => return Err("invalid_response"),
        };
        let bond_changed = willing && !self.memories.contains(&response);
        if bond_changed {
            self.memories.push(response);
            self.bond += 1;
        }
        Ok(Event {
            bond: self.bond,
            bond_changed,
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use Action::*;
    use Response::*;

    fn play(player: &str, creature: &str, action: Action, response: Response) -> Play {
        Play {
            player: player.into(),
            creature: creature.into(),
            action,
            response,
        }
    }

    #[test]
    fn moss_needs_a_close_look_before_chasing() {
        let mut state = State::default();
        let chase = play("p2", "moss", Throw, Chase);
        assert_eq!(state.apply(&chase), Err("invalid_response"));
        assert_eq!(state.apply(&play("p2", "moss", Kick, Ignore)).unwrap().bond, 0);
        assert_eq!(state, State::default());
        assert_eq!(state.apply(&play("p2", "moss", Retrieve, Inspect)).unwrap().bond, 1);
        assert_eq!(state.apply(&chase).unwrap().bond, 2);
        assert_eq!(state.creatures[0].bond, 0);
        assert_eq!(state.validate(), Ok(()));
    }

    #[test]
    fn chasing_a_different_kick_is_still_the_same_memory() {
        let mut state = State::default();
        assert!(state.apply(&play("p1", "pip", Throw, Chase)).unwrap().bond_changed);
        let again = state.apply(&play("p1", "pip", Kick, Chase)).unwrap();
        assert_eq!(
            again,
            Event {
                bond: 1,
                bond_changed: false
            }
        );
        assert_eq!(state.apply(&play("p1", "pip", Retrieve, Nudge)).unwrap().bond, 2);
        assert_eq!(state.validate(), Ok(()));
    }

    #[test]
    fn rejects_forged_pairs_and_inconsistent_observations_without_side_effects() {
        let mut state = State::default();
        for (observation, error) in [
            (play("p3", "pip", Throw, Chase), "unknown_player"),
            (play("p2", "pip", Throw, Chase), "wrong_creature"),
            (play("p1", "pip", Retrieve, Chase), "invalid_response"),
            (play("p1", "pip", Retrieve, Inspect), "invalid_response"),
            (play("p2", "moss", Retrieve, Nudge), "invalid_response"),
            (play("p1", "pip", Throw, Nudge), "invalid_response"),
        ] {
            assert_eq!(state.apply(&observation), Err(error));
            assert_eq!(state, State::default());
        }
    }

    #[test]
    fn recovery_rejects_impossible_history_and_inflated_bonds() {
        let mut state = State::default();
        state.creatures[1].bond = 2;
        assert!(state.validate().is_err());
        state.creatures[1].memories = vec![Inspect, Inspect];
        assert!(state.validate().is_err());
        state.creatures[1].memories = vec![Chase, Inspect];
        assert!(state.validate().is_err());
        state.creatures[1].memories = vec![Inspect, Chase];
        assert_eq!(state.validate(), Ok(()));
        state.creatures.swap(0, 1);
        assert!(state.validate().is_err());
    }
}
