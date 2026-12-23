# Play in Reedwake

Two gatherers put down their baskets beside a meadow of reeds. A ball woven from the leftover stems rolls away. Who follows it?

## In the current clearing

Kick a loose ball, retrieve it, or throw it from your hands. On pickup you briefly hold the ball low in front of you. Try this near your companion. A friend can join by sending it back across the clearing. Leave it in the grass whenever you like.

**Pip** (`p1`, playful) has a tail like a curled reed. It straightens just before a sprint. Pip wants to see the ball move and noses it when you pick it up nearby. The nudge is an animation. It leaves the ball in your hands.

**Moss** (`p2`, curious) fans out a pair of whiskers to feel the weave. Once Moss remembers an inspection, a later kick starts a chase. Moss pauses longer than Pip and runs more slowly.

## What the world remembers

| Action by the bonded player | Pip | Moss |
| --- | --- | --- |
| Throw or kick | Chase | Chase after an earlier inspection |
| Retrieve within 280 cm of the creature, measured from the offered ball | Nudge | Inspect |
| Retrieve farther away | Ignore | Ignore |

Only the acting player's partner reacts. The rules above are deterministic. Neither creature initiates play yet. The first time each creature shares a distinct response with its partner, it remembers that response. A throw and a kick leading to a chase make one memory. Ignoring an invitation earns and loses nothing.

Bond counts those memories, currently zero to two per pair. Keep the count in debug tools. Show familiarity through behaviour. There is no reset, streak, prize or penalty for stopping. Agility starts at 8 for Pip and 5 for Moss. These are placeholder stats with no influence on persistence rules.

The [headless prototype](../web/src/world/domain.rs) checks reported observations and records memories. The [Unreal server](unreal.md) drives movement, cues and the physical exchange.

## What needs testing

Moss is the first example of a shared experience changing future behaviour. There are two ways to miss it. Moss can inspect on the very first pickup, and after inspection both creatures chase. A player may only see a slower Pip. In the [first playtest](playtest.md), watch for a player changing a throw because of what they think a creature wants.

## Could Pip play it back?

If players leave the creatures out of their game, try one change. When Pip catches up to a slowly rolling ball during a chase, Pip crouches, then taps it a short distance back towards the thrower or kicker. A player who notices the crouch can run to receive it or step in and collect the ball. A fast pass should still sail past Pip.

Keep the tap separate from the pickup nudge. Unreal checks for a loose ball in reach at contact, cancels if someone takes it and permits at most one tap per chase. A tap starts no further chase and creates no memory. Leave Moss unchanged for comparison.

Keep the change if players start setting up returns and can still pass to each other freely. If they steer around Pip to protect the ball, try a visible invitation without the impulse. If they already involve Pip in the baseline, first find out what they would miss by changing it.
