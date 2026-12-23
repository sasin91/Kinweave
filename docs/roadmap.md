# Development plan · draft

**Next milestone** · Two people can play at the same time, and at least one of them changes a pass because of a creature. Look for an example they can tell us about afterwards.

## Review of the first clearing

| What we have | What we still need to learn |
| --- | --- |
| [Two scripted clients](verification.md) agree on possession, releases and reactions. The ball is a shared physical object. | Can two people comfortably aim, recover a missed pass and invent something together? Only one local window takes input at a time. |
| [Moss remembers an inspection](game-design.md) across a restart. Repetition adds no bond. | Does a player notice the change? Can they still tell the creatures apart by behaviour once both chase? |
| The orange curl and green whiskers give each creature a distinct silhouette in the [clearing](reedwake.png). | Can players read intent while watching the ball? The enclosed field has little reason to explore yet. |

The big risk is that people enjoy catch while the creatures are spectators. Ball handling, creature legibility and the desire to include a creature are three separate questions. Test them in that order.

## First development pass

1. **Rehearse today · Design.** Run the [one-person session](playtest.md) with the current build. Log missed inputs, aim, pickup timing and anything mistaken for a bug. Keep the original behaviour available for comparison.
2. **Enable a pair · Unreal and tools.** In parallel, check available hardware. With two Linux stations, prototype an explicit private LAN address for Unreal host and join. Keep loopback as the default and Rust local to the host. With one station, first check whether two controllers and separate local views are feasible. Build only one route. Document it in [Linux setup](unreal.md) once both people can move, look and act simultaneously.
3. **Check the shared ball · Verification.** On the chosen setup, contest a pickup, exchange passes in both directions and disconnect the guest while holding. Both views must agree on one holder and the ball must be recoverable. Repeat the race with added delay. Check for skipped saves and rerun [automated checks](verification.md).
4. **Watch fresh players · Design and lead.** Run the [pair session](playtest.md) with a fresh save per pair. Compare independent sessions before generalizing. Review one specific moment, pick the earliest obstacle below and change one thing. Repeat the same session.

## Choose the next change from the evidence

| Observation | Next experiment | What would justify keeping it |
| --- | --- | --- |
| People fight the controls | Adjust the most frequent source of trouble, such as feedback during the pickup delay. | Both can recover a miss and return a pass unaided. |
| People see Moss pause but assume a bug | Let Moss lean towards a nearby ball before inspection. | Players try an offer and can predict what Moss does next. |
| People pass comfortably and ignore the creatures | Try [Pip playing it back](game-design.md#could-pip-play-it-back). | Players deliberately set up returns. They can still bypass Pip. |
| Players already invent games with both companions | Revisit the same save with the same seats. | People recognize a remembered behaviour and use it in a new way. |

**Engineering boundary.** Treat the clearing like a TrinityCore map update. Unreal resolves contact immediately. Rust accepts validated memories as they arrive. A second simulation tick would add delay without helping a tap. Preserve the [current contract](architecture.md) for these experiments. Before testing long-term attachment, address skipped observations during outages and the fact that seats follow connection order.

## Beyond the ball · for owner review

If the pair test works, take one thing people invented into the [life of the camp](game-vision.md#seasonal-life-to-explore). Try a movable rush mat at one slippery bank. Can a solo gatherer make a crossing easier and a pair use the same mat to catch a pass? Stage the surface locally before considering a seasonal calendar.

Later, explore one learned behaviour useful in gathering and danger. See whether it suggests a specialization without locking anyone into a role. Defer genetics, combat systems, additional regions, accounts, economy and public hosting until a specific play question needs them.
