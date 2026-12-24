# Play in Reedwake

Two gatherers put down their baskets beside a meadow of reeds. A ball woven from the leftover stems rolls away. Who follows it?

## In the current clearing

Kick a loose ball, retrieve it, or throw it from your hands. On pickup you briefly hold the ball low in front of you. Try this near your companion. A friend can join by sending it back across the clearing. Leave it in the grass whenever you like.

**Pip** (`p1`, playful) has a tail like a curled reed. It straightens just before a sprint. Pip wants to see the ball move and noses it when you pick it up nearby. The nudge is an animation. It leaves the ball in your hands.

**Moss** (`p2`, curious) fans out a pair of whiskers to feel the weave. Once Moss remembers an inspection, a later kick starts a chase. Moss pauses longer than Pip and runs more slowly.

## What the world remembers

| Action by the bonded player | Pip | Moss |
| --- | --- | --- |
| Throw or kick | Chase; `sense_current` | Chase or `sense_current` after an earlier inspection |
| Retrieve within 280 cm of the creature, measured from the offered ball | Nudge | Inspect; `sense_current` |
| Retrieve farther away | Ignore | Ignore |

Only the acting player's partner reacts. The rules above are deterministic. Neither creature initiates play yet. The first time each creature shares a distinct response with its partner, it remembers that response. A throw and a kick leading to a chase make one memory. Repeating `sense_current` adds no bond. Ignoring an invitation earns and loses nothing.

Bond counts those memories, currently zero to three per pair. Keep the count in debug tools. Show familiarity through behaviour. There is no reset, streak, prize or penalty for stopping. Agility starts at 8 for Pip and 5 for Moss. These are placeholder stats with no influence on persistence rules.

The [headless prototype](../web/src/world/domain.rs) checks reported observations and records memories. The [Unreal server](unreal.md) drives movement, cues and the physical exchange.

## The First Basket

> When the river rose, a little creature slipped through a gap in the weave. Golden seeds fell from its fur. The others followed that trail home.

Camp leaves one strand unfinished for a visitor. A blue pennant marks the basket in the meadow. This optional story belongs to the whole clearing. There's no acceptance screen, expiry or reward counter.

1. **Find a strand.** Interact with either bundle in the eastern shallows, even from a low-flying wyrm. A companion who reads currents can help find one. The first reed appears at the basket for everyone.
2. **Leave a gap.** Anyone can weave that reed on foot within two metres of the basket. Free your hands first. A golden band and ribbons remain, with an opening for the little creature. A returning visitor can pick up where you left off.
3. **Sink a shot.** Toss the ball down through the woven rim. Golden seeds fly and the ball can roll back out through the gap. Can Pip tap it back to a friend waiting on a rush mat?

All three checkboxes stay visible in order under the F1 tracker, separate from its five activities. The next step is gold. Either player can finish the story for both. The basket stays open for more shots and every goal scatters seeds. Only the first checks off the quest. There is no extra bond for scoring. Ordinary play can still teach a creature something new.

The proposed follow-up, [The Third Share](first-hunt.md), follows the golden seeds to Sora and Brine. A wyrm offers a hunting hammer. The first catch reveals why camp leaves a gap in the weave.

## A place by the fire

Playable now by the fire near the blue pennant, awaiting a playtest ([controls and numbers](unreal.md#playing-by-the-fire)). Someone starts tapping a frame drum by the fire. A friend answers on a reed flute. Pip tries to keep up, runs out of paws and starts using the tail. When the flute falls quiet, Moss whistles the last sound back. Leave a space and see who fills it.

- Try a drum and a flute that can be picked up and put down like the ball. Let a player tap, hold or rest freely. A passerby can join, listen, dance or keep walking. A solo player can trade phrases with a companion.
- Let the score fall quiet while people play. Leave the wind, the fire and the players audible. Keep the wyrm’s calling horn distinct so playing music never summons a mount.
- Try **morale** as a shared change in behaviour. A wary companion might settle close enough to accept an invitation to play. Pip might bring the ball over unprompted. A quiet visit or familiar game can bring the same ease. Listening counts. Repetition adds no stacking bonuses or permanent bond.
- Watch for the moment someone leaves a gap for another player. The advantage is a flight vigor boost of at most 15%. If the group feels it has to perform before every hunt, remove the advantage and keep the social reactions.

## What needs testing

Moss is the first example of a shared experience changing future behaviour. There are two ways to miss it. Moss can inspect on the very first pickup, and after inspection both creatures chase. A player may only see a slower Pip. In the [first playtest](playtest.md), watch for a player changing a throw because of what they think a creature wants.

## Could Pip play it back?

Pip's crouch-and-tap experiment is now implemented in Unreal for playtesting. When Pip catches up to a slow loose ball during a chase (`Speed2D <= 450 cm/s`, `Z <= 75 cm`, `|Vz| <= 180 cm/s`, `Dist2D <= 135 cm`), Pip enters a `0.35s` `crouch` telegraph aimed toward the thrower or kicker, then follows through with a `0.45s` `tap` that applies a gentle return impulse (`Dir2D * 540 + Up * 115`) before returning to `idle`. A player who notices the crouch can run to receive it or step in and collect the ball. Fast passes sail past Pip untouched.

Keep the tap separate from the pickup nudge. Both states are transient and Unreal-only: collecting the ball (or the ball leaving reach, accelerating above `500 cm/s`, or rising above `85 cm`) during `crouch` cancels cleanly without tapping. Pip makes at most one tap per chase. A tap starts no further chase and creates no memory, bond or Rust observation. Moss stays unchanged for comparison and never enters `crouch` or `tap`.

After human playtests, keep the change if players start setting up returns and can still pass to each other freely. If they steer around Pip to protect the ball, try a visible invitation without the impulse. If they already involve Pip without using the return, check what they would miss by keeping it.

## Across the eastern bank (Milestone 3)

East of the central meadow, the clearing opens onto three distinct surfaces before reaching the outer reed bank:

- **Wet clay bank** (`X ∈ [920, 1380], |Y| <= 950`): dark ochre clay streaked with slick puddles that softens footing unless covered.
- **Shallow river** (`X ∈ [1380, 1980], |Y| <= 1150`): teal-slate water marked with lighter downstream current streaks along `+Y`, stepping pebbles and flanking reed clumps. Loose balls and footing feel the gentle downstream drift.
- **Mossy far shore** (`X ∈ [1980, 2320], |Y| <= 1050`): a quiet green-gold bank across the shallows so wading over feels like reaching somewhere separate from the meadow.

Movable **woven rush mats** (`~190 × 130 cm`) sit flat on the ground and can be picked up and tucked under an arm (`F` for Pip, `H` for Moss, `X`/Square on gamepad), then laid down ahead of you. When flat, a mat overrides the surface underneath (`AReedClearing::SurfaceAt`): it gives firm footing on slippery wet clay and catches rolling balls that pass across it. Everything on the riverbank and mats stays purely physical and Unreal-side—no new memory, bond or Rust persistence rules are added.

## Reading the current (Milestone 4)

The shallow river now follows a 10-second current cycle: calm for 6 seconds, a **surge warning** from 6.0–7.5 seconds, and an active **river surge** from 7.5–10.0 seconds. Outside the ford, surging water pushes loose balls harder downstream (`+Y`, target speed `260 cm/s` instead of `120 cm/s`).

- **Hidden ford** (`X ∈ [1380, 1980], |Y| <= 140`): a subtle pale gravel-shoal bar marks calmer water across the shallows that stays sheltered from the surge.
- **Drifting reed forage** (`AReedForage`): river-reed bundles bob gently above the shallows. Gathering within 200 cm hides the bundle for 8 seconds before it respawns.
- **Durable `sense_current` memory:** once Pip learns `sense_current` from a throw or kick (or Moss learns it from a retrieve, or from a throw/kick after inspecting), the partner highlights nearby available forage, guides toward the ford and signals the approaching river surge before it arrives. Repeating `sense_current` adds no further bond (max bond 3 per creature).
