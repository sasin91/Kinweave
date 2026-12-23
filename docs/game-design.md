# Play in Reedwake

Two gatherers put down their baskets beside a meadow of reeds. A ball woven from the leftover stems rolls away. Who follows it?

## What a player can try

Kick a loose ball, retrieve it, or throw it from your hands. Retrieving brings it briefly to a creature's nose before pickup. Try offering it near a quiet companion. A friend can join by sending it back across the clearing. Leave it in the grass whenever you like.

**Pip** (`p1`, playful) has a tail like a curled reed. It straightens just before a sprint. Pip wants to see the ball move and sometimes noses it as you pick it up.

**Moss** (`p2`, curious) fans out a pair of whiskers to feel the weave. Give Moss a chance to inspect the ball up close and a later kick might start a chase.

## What the world remembers

| Action by the bonded player | Pip | Moss |
| --- | --- | --- |
| Throw or kick | Chase | Chase after an earlier inspection |
| Retrieve | Nudge | Inspect |

Either creature may ignore any invitation. The prototype reacts to the bonded player. A later playtest can explore joining another player’s invitation without changing bond. The first time each creature shares a distinct response with its partner, it remembers that response. A throw and a kick leading to a chase make one memory. Ignoring an invitation earns and loses nothing.

Bond counts those memories, currently zero to two per pair. Keep the count in debug tools. Show familiarity through behaviour. There is no reset, streak, prize or penalty for stopping. Agility starts at 8 for Pip and 5 for Moss. These are placeholder stats with no influence on persistence rules.

The [headless prototype](../web/src/world/domain.rs) checks reported observations and records memories. The [Unreal server](unreal.md) drives movement, cues and the physical exchange.

## First playtest

Hide the debug tools. Can a player discover why Moss hangs back? Does a second player start inventing passes without a prompt? After both creatures have seen everything, watch whether the players still want another throw.
