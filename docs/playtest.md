# Reedwake playtest

**Facilitator copy.** Watch for a player who changes a pass because of a creature. Write down what happened just before and after. Keep the design notes, logs and bond counts out of view.

## Set up

Build using the [Linux instructions](unreal.md). From the repository root, start a separate world for each session in a fresh terminal. Keep the printed path for a return visit.

```sh
export KINWEAVE_DATA="$(mktemp -d)"
echo "$KINWEAVE_DATA"
tools/reedwake world
```

- **One person.** Start `tools/reedwake host` in another terminal for Pip. To observe Moss, start `tools/reedwake join` once the host loads and give the player the second window. Leave the other window idle. Use a fresh world for each first encounter.
- **Two people.** Start `tools/reedwake local` in another terminal for **two separate 1280x720 windows** (Player 1/Pip and Player 2/Moss), each using the same standard controls in its own window. Add `--split` for single-window vertical split-screen with shared-keyboard bindings for Player 2 (`--horizontal` for top/bottom split), or `--gamepad-p2` so Player 1 keeps keyboard and mouse while Player 2 uses Gamepad 0. Without `--gamepad-p2`, Gamepad 0 goes to Player 1 and Gamepad 1 to Player 2. Check that both players can move before starting.

Before handing over controls, run `node tools/play.mjs` without arguments in another terminal to confirm revision 0. Look for `Reedwake ready at revision 0` in the host log under `game/Saved/Logs/`. Close game windows and stop the world with Ctrl+C between sessions.

For a return visit, run `KINWEAVE_DATA="/path/printed/earlier" tools/reedwake world` while the temporary directory still exists. Keep the same seating order and check the previous memories have returned.

## Give players only this

> Spend a few minutes here however you like. You can stop whenever you want.
>
> **Both players (separate windows):** Move with WASD. Look with the mouse and zoom with the wheel. Hold LeftShift to Sprint on foot (or tap for Gust Surge in flight). Space jumps (or Wingbeat in flight). E interacts (picks up the ball, gathers reeds/forage even while mounted, picks up or places a rush mat, or mounts a wyrm). H calls your wyrm. X dismounts the wyrm. Left-click throws the ball. Right-click kicks a loose ball (or Gust Surge in flight). Tab opens the Character & Wyrm Pane. Esc closes the pane or opens the Game Menu.
>
> **Player 2 in `local --split` only:** Move with I/J/K/L. Look with the arrow keys. Hold RCtrl to Sprint on foot (or tap for Gust Surge in flight). RightShift jumps (or Wingbeat in flight). U interacts. N calls your wyrm. M dismounts the wyrm. O throws. P kicks a loose ball. Backspace opens the Character & Wyrm Pane.
>
> **Gamepad (if used):** Left stick moves (L3 toggles Sprint). Right stick looks. Y/Triangle jumps. A/Cross interacts. DPad Up calls your wyrm. DPad Down dismounts. RB/RT throws. B/Circle/LB kicks a loose ball.
>
> Press **F1** at any time to toggle the top-left shortcut card and top-right activity tracker.

Let players talk. If someone gets stuck, give just enough help to continue and record the prompt. (With `local --gamepad-p2`, Player 1 keeps keyboard and mouse and Player 2 uses Gamepad 0.)

## Watch before asking

1. Can they tell when the ball is in hand? Note early throws, missed pickups and how they recover. In a pair, who initiates a return pass?
2. Did Moss's partner kick before the first inspection? An immediate pickup can skip the contrast. Mark it **unseen** if they never had the opportunity to see Moss hang back.
3. Write down the first time someone adjusts aim, timing or position for a creature. What happened next? Record a made-up rule, a quiet moment or a decision to stop just as readily.
4. Check memories privately with `node tools/play.mjs`. If both creatures reach three memories, note what players freely do afterwards. Leave this unanswered if the session ends earlier. Never ask them to finish the set.
5. Note whether players notice Pip's crouch before a tap and deliberately set up or step in to intercept a return—or steer away to protect the ball.
6. Note whether players explore the eastern clay bank and shallow river, and whether they discover alternative uses for the woven rush mats (such as bridging slippery clay, catching rolling balls, or staging play across the bank).
7. Note whether either player discovers `sense_current` along the shallow river—and whether they use the creature's warning, ford guidance or drifting reed forage highlight after learning it.
8. Note whether players spot the open northern bank and woven pennants on the Launch Cliff, mount a wyrm (`E`), dismount (`X`), and discover the fjord's ridge-lift ribbons and ascending mist-ring thermals without prompting.

9. Does the first gatherer recognize where the reed went? Watch who weaves it, who notices the opening and what they do next. Record whether the pair tries the ball again, makes up a rule or simply moves on.

10. Does anyone pick up the drum or flute unprompted? Watch for a player leaving a gap for the other, or for Moss's reply. Note whether anyone returns to the fire just to refill morale before flying.

After free play, have one partner sound the horn and step away. Can the other tell where the wyrm will land? Try a call during the flute passage. Check whether both players can hear the signal and still hear the wind after it fades.

For a separate **return visit**, stop after gathering with `First Basket · gathered` visible in the private harness. Restart the world and Unreal, then let a different visitor explore. Do they understand that someone left a strand for them? Check for two marked boxes after weaving. Retrieve the ball with E, wait for it to lift, face the basket from a few metres away and left-click. A kick or a wide throw should leave the timeline at 2/3. A basket should scatter seeds, check the last box for both partners and restore at 3/3 after a restart. Keep this directed check separate from free play.

Ask each player separately **“What did you think would happen on that last pass?”** and **“What would you try if you came back?”** Let them name what mattered.

If the contrast was unseen, optionally run a separate directed check in a fresh world. Have the second player kick first. Restart just the Unreal windows to reset the ball. Have the same player retrieve at spawn, then throw once the inspection is saved. Keep prompted results separate from discoveries. A skipped save makes the learning check inconclusive.

## Session note

| Field | Notes |
| --- | --- |
| Build, setup, seats, fresh or returning | |
| Observed action → creature response → next player choice | |
| Player’s words | |
| Handling trouble, help given, skipped saves, unseen moments | |
| What kept them playing or made them stop | |
| One change to try, or reason to keep the current version | |
