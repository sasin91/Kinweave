use serde::de::IntoDeserializer;
use serde::{Deserialize, Deserializer, Serialize};

// Unit enums also accept object notation by default. Keep the basket protocol string-only.
fn string_enum<'de, D: Deserializer<'de>, T: Deserialize<'de>>(input: D) -> Result<T, D::Error> {
    T::deserialize(String::deserialize(input)?.into_deserializer())
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct State {
    pub creatures: [Creature; 2],
    #[serde(default, deserialize_with = "string_enum")]
    pub basket: Basket,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Basket {
    #[default]
    Empty,
    Gathered,
    Woven,
    Scored,
}

impl Basket {
    pub fn steps(self) -> &'static [BasketAction] {
        use BasketAction::*;
        match self {
            Self::Empty => &[],
            Self::Gathered => &[Gather],
            Self::Woven => &[Gather, Weave],
            Self::Scored => &[Gather, Weave, Score],
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum BasketAction {
    Gather,
    Weave,
    Score,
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
#[serde(untagged, deny_unknown_fields)]
pub enum Play {
    Companion(CompanionPlay),
    Basket {
        player: String,
        #[serde(deserialize_with = "string_enum")]
        action: BasketAction,
    },
}

impl Play {
    pub fn player(&self) -> &str {
        match self {
            Self::Companion(play) => &play.player,
            Self::Basket { player, .. } => player,
        }
    }
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct CompanionPlay {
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
    SenseCurrent,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(untagged)]
pub enum Event {
    Companion(BondEvent),
    Basket { basket: Basket },
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct BondEvent {
    pub bond: u8,
    pub bond_changed: bool,
}

impl Default for State {
    fn default() -> Self {
        Self {
            basket: Basket::Empty,
            creatures: [
                Creature::new("pip", "p1", Personality::Playful, 8),
                Creature::new("moss", "p2", Personality::Curious, 5),
            ],
        }
    }
}

impl State {
    pub fn advance_basket(&mut self, action: BasketAction) -> Result<Basket, &'static str> {
        self.basket = match (self.basket, action) {
            (Basket::Empty, BasketAction::Gather) => Basket::Gathered,
            (Basket::Gathered, BasketAction::Weave) => Basket::Woven,
            (Basket::Woven, BasketAction::Score) => Basket::Scored,
            _ => return Err("invalid_basket_stage"),
        };
        Ok(self.basket)
    }

    pub fn apply(&mut self, play: &CompanionPlay) -> Result<BondEvent, &'static str> {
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
            (Action::Throw | Action::Kick, Response::SenseCurrent) => {
                if creature.personality == Personality::Curious && !creature.memories.contains(&Response::Inspect) {
                    return Err("invalid_response");
                }
                creature.remember(Response::SenseCurrent)
            }
            (Action::Retrieve, Response::SenseCurrent) => {
                if creature.personality != Personality::Curious {
                    return Err("invalid_response");
                }
                creature.remember(Response::SenseCurrent)
            }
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

    fn remember(&mut self, response: Response) -> Result<BondEvent, &'static str> {
        let willing = match (self.personality, response) {
            (_, Response::Ignore) => false,
            (Personality::Playful, Response::Chase | Response::Nudge | Response::SenseCurrent) => true,
            (Personality::Curious, Response::Inspect | Response::SenseCurrent) => true,
            (Personality::Curious, Response::Chase) if self.memories.contains(&Response::Inspect) => true,
            _ => return Err("invalid_response"),
        };
        let bond_changed = willing && !self.memories.contains(&response);
        if bond_changed {
            self.memories.push(response);
            self.bond += 1;
        }
        Ok(BondEvent {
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

    fn play(player: &str, creature: &str, action: Action, response: Response) -> CompanionPlay {
        CompanionPlay {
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
            BondEvent {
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

    #[test]
    fn pip_learns_sense_current_from_throw_or_kick_only() {
        let mut state = State::default();
        assert_eq!(
            state.apply(&play("p1", "pip", Retrieve, SenseCurrent)),
            Err("invalid_response")
        );
        assert_eq!(state, State::default());

        assert_eq!(
            state.apply(&play("p1", "pip", Throw, SenseCurrent)).unwrap(),
            BondEvent {
                bond: 1,
                bond_changed: true
            }
        );
        assert_eq!(
            state.apply(&play("p1", "pip", Kick, SenseCurrent)).unwrap(),
            BondEvent {
                bond: 1,
                bond_changed: false
            }
        );
        assert_eq!(state.apply(&play("p1", "pip", Throw, Chase)).unwrap().bond, 2);
        assert_eq!(state.apply(&play("p1", "pip", Retrieve, Nudge)).unwrap().bond, 3);
        assert_eq!(state.validate(), Ok(()));
    }

    #[test]
    fn moss_learns_sense_current_from_retrieve_or_after_inspect() {
        let mut state = State::default();
        assert_eq!(
            state.apply(&play("p2", "moss", Throw, SenseCurrent)),
            Err("invalid_response")
        );
        assert_eq!(
            state.apply(&play("p2", "moss", Kick, SenseCurrent)),
            Err("invalid_response")
        );
        assert_eq!(state, State::default());

        assert_eq!(
            state.apply(&play("p2", "moss", Retrieve, SenseCurrent)).unwrap(),
            BondEvent {
                bond: 1,
                bond_changed: true
            }
        );
        assert_eq!(
            state.apply(&play("p2", "moss", Retrieve, SenseCurrent)).unwrap(),
            BondEvent {
                bond: 1,
                bond_changed: false
            }
        );
        // Retrieve->SenseCurrent does not unlock Throw/Kick->SenseCurrent without Inspect.
        assert_eq!(
            state.apply(&play("p2", "moss", Throw, SenseCurrent)),
            Err("invalid_response")
        );
        assert_eq!(state.apply(&play("p2", "moss", Retrieve, Inspect)).unwrap().bond, 2);
        assert_eq!(
            state.apply(&play("p2", "moss", Throw, SenseCurrent)).unwrap(),
            BondEvent {
                bond: 2,
                bond_changed: false
            }
        );
        assert_eq!(state.apply(&play("p2", "moss", Kick, Chase)).unwrap().bond, 3);
        assert_eq!(state.validate(), Ok(()));
    }

    #[test]
    fn recovery_validates_sense_current_memories() {
        let mut state = State::default();
        state.creatures[0].memories = vec![SenseCurrent, Chase, Nudge];
        state.creatures[0].bond = 3;
        state.creatures[1].memories = vec![SenseCurrent, Inspect, Chase];
        state.creatures[1].bond = 3;
        assert_eq!(state.validate(), Ok(()));

        // Duplicate SenseCurrent must be rejected.
        state.creatures[0].memories = vec![SenseCurrent, SenseCurrent];
        state.creatures[0].bond = 2;
        assert!(state.validate().is_err());

        // SenseCurrent does not substitute for Inspect before Chase.
        state.creatures[0].memories = Vec::new();
        state.creatures[0].bond = 0;
        state.creatures[1].memories = vec![SenseCurrent, Chase];
        state.creatures[1].bond = 2;
        assert!(state.validate().is_err());

        // Inflated bond beyond learned memories must be rejected.
        state.creatures[1].memories = vec![SenseCurrent, Inspect, Chase];
        state.creatures[1].bond = 4;
        assert!(state.validate().is_err());
    }
}
