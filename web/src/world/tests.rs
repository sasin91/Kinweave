use std::fs;

use super::*;
use domain::{Action, CompanionPlay, Response};

fn chase() -> Play {
    Play::Companion(CompanionPlay {
        player: "p1".into(),
        creature: "pip".into(),
        action: Action::Throw,
        response: Response::Chase,
    })
}

#[tokio::test]
async fn overload_rejects_immediately_and_shutdown_drains_the_accepted_queue() {
    let directory = tempfile::tempdir().unwrap();
    let (shutdown, stop) = watch::channel(false);
    let (world, run) = World::open(directory.path(), stop).unwrap();
    for _ in 0..QUEUE {
        let (reply, _) = oneshot::channel();
        world
            .commands
            .try_send(Observation {
                sequence: 1,
                play: chase(),
                reply,
            })
            .unwrap();
    }
    assert_eq!(world.observe(1, chase()).await, error("busy"));
    shutdown.send_replace(true);
    run.await.unwrap();
    assert_eq!(world.snapshot.borrow().revision(), 1);
    assert_eq!(world.observe(2, chase()).await, error("unavailable"));
    let (_, saved) = Storage::open(directory.path()).unwrap();
    assert_eq!(saved.revision(), 1);
}

#[tokio::test]
async fn racing_identical_observations_commit_only_once() {
    let directory = tempfile::tempdir().unwrap();
    let (shutdown, stop) = watch::channel(false);
    let (world, run) = World::open(directory.path(), stop).unwrap();
    let owner = tokio::spawn(run);
    let (a, b) = tokio::join!(world.observe(1, chase()), world.observe(1, chase()));
    assert_ne!(a["duplicate"], b["duplicate"]);
    assert_eq!((a["revision"].as_u64(), b["revision"].as_u64()), (Some(1), Some(1)));
    shutdown.send_replace(true);
    owner.await.unwrap().unwrap();
}

#[tokio::test]
async fn slow_subscriber_recovers_with_one_snapshot_then_contiguous_events() {
    let directory = tempfile::tempdir().unwrap();
    let (shutdown, stop) = watch::channel(false);
    let (world, run) = World::open(directory.path(), stop).unwrap();
    let owner = tokio::spawn(run);
    let mut reader = world.subscribe();
    assert_eq!(reader.sync()["revision"], 0);
    let count = HISTORY as u64 + 1;
    for sequence in 1..=count {
        assert_eq!(world.observe(sequence, chase()).await["revision"], sequence);
    }
    let recovered = reader.receive().await.unwrap();
    assert_eq!(recovered["type"], "snapshot");
    assert_eq!(recovered["revision"], count);
    assert_eq!(recovered["state"]["creatures"][0]["bond"], 1);
    world.observe(count + 1, chase()).await;
    let next = reader.receive().await.unwrap();
    assert_eq!(next["type"], "event");
    assert_eq!(next["revision"], count + 1);
    shutdown.send_replace(true);
    owner.await.unwrap().unwrap();
}

#[tokio::test]
async fn failed_commit_stops_the_owner_without_publishing() {
    let directory = tempfile::tempdir().unwrap();
    let (_shutdown, stop) = watch::channel(false);
    let (world, run) = World::open(directory.path(), stop).unwrap();
    fs::create_dir(directory.path().join("reedwake-v1.tmp")).unwrap();
    let mut reader = world.subscribe();
    let owner = tokio::spawn(run);
    assert_eq!(world.observe(1, chase()).await, error("unavailable"));
    assert!(owner.await.unwrap().is_err());
    assert_eq!(reader.receive().await, None);
    assert_eq!(reader.sync()["revision"], 0);
}

#[test]
fn exclusive_directory_rejects_corruption_and_ignores_staging() {
    let directory = tempfile::tempdir().unwrap();
    let path = directory.path();
    fs::write(path.join("reedwake-v1.tmp"), "incomplete").unwrap();
    let (storage, save) = Storage::open(path).unwrap();
    assert!(Storage::open(path).is_err());
    let Outcome::Accepted(next, _) = save.observe(1, &chase()).unwrap() else {
        panic!()
    };
    storage.commit(&next).unwrap();
    drop(storage);

    let file = path.join("reedwake-v1.json");
    let mut corrupt = serde_json::to_value(next.as_ref()).unwrap();
    corrupt["players"][0]["last"]["response"] = json!("ignore");
    fs::write(&file, corrupt.to_string()).unwrap();
    assert!(Storage::open(path).is_err());
    fs::write(&file, "{").unwrap();
    assert!(Storage::open(path).is_err());
}

fn basket(player: &str, action: &str) -> Play {
    serde_json::from_value(json!({"player":player,"action":action})).unwrap()
}

#[test]
fn basket_commands_are_distinct_from_creature_observations() {
    for invalid in [
        json!({"player":"p1","action":"weave","creature":"pip"}),
        json!({"player":"p1","action":"gather","response":null}),
        json!({"player":"p1","action":"score","points":10}),
        json!({"player":"p1","action":"gather","creature":"pip","response":"nudge"}),
        json!({"player":"p1","action":"weave","basket":"woven"}),
        json!({"player":"p1","action":"retrieve"}),
        json!({"player":"p2","action":"reset"}),
        json!({"player":"p1","action":{"gather":null}}),
        json!({"player":"p1","action":0}),
        json!(["p1", "gather"]),
    ] {
        assert!(serde_json::from_value::<Play>(invalid.clone()).is_err(), "{invalid}");
    }
}

#[tokio::test]
async fn shared_basket_survives_each_restart_and_retries_without_bond_changes() {
    let directory = tempfile::tempdir().unwrap();
    let gather = basket("p1", "gather");
    let weave = basket("p2", "weave");
    let score = basket("p1", "score");
    let (shutdown, stop) = watch::channel(false);
    let (world, run) = World::open(directory.path(), stop).unwrap();
    let owner = tokio::spawn(run);
    let mut reader = world.subscribe();
    let initial = reader.sync();
    assert_eq!(initial["state"]["basket"], "empty");
    assert_eq!(world.observe(1, basket("p3", "gather")).await, error("unknown_player"));
    assert_eq!(world.observe(1, weave.clone()).await, error("invalid_basket_stage"));
    assert_eq!(world.observe(1, score.clone()).await, error("invalid_basket_stage"));
    assert_eq!(world.observe(1, gather.clone()).await["revision"], 1);
    let event = reader.receive().await.unwrap();
    assert_eq!(event["play"], json!({"player":"p1","action":"gather"}));
    assert_eq!(event["event"], json!({"basket":"gathered"}));
    assert_eq!(
        world.observe(1, basket("p2", "gather")).await,
        error("invalid_basket_stage")
    );
    shutdown.send_replace(true);
    owner.await.unwrap().unwrap();

    let (shutdown, stop) = watch::channel(false);
    let (world, run) = World::open(directory.path(), stop).unwrap();
    let owner = tokio::spawn(run);
    let mut reader = world.subscribe();
    assert_eq!(reader.sync()["state"]["basket"], "gathered");
    assert_eq!(world.observe(1, gather.clone()).await["duplicate"], true);
    assert_eq!(world.observe(1, chase()).await, error("sequence_conflict"));
    assert_eq!(world.observe(2, score.clone()).await, error("invalid_basket_stage"));
    assert_eq!(world.observe(1, weave.clone()).await["revision"], 2);
    assert_eq!(reader.receive().await.unwrap()["event"], json!({"basket":"woven"}));
    assert_eq!(world.observe(2, weave.clone()).await, error("invalid_basket_stage"));
    assert_eq!(world.observe(2, gather.clone()).await, error("invalid_basket_stage"));
    shutdown.send_replace(true);
    owner.await.unwrap().unwrap();

    let (shutdown, stop) = watch::channel(false);
    let (world, run) = World::open(directory.path(), stop).unwrap();
    let owner = tokio::spawn(run);
    let mut reader = world.subscribe();
    assert_eq!(reader.sync()["state"]["basket"], "woven");
    assert_eq!(world.observe(1, gather).await["duplicate"], true);
    assert_eq!(world.observe(1, weave).await["duplicate"], true);
    assert_eq!(world.observe(2, score.clone()).await["revision"], 3);
    assert_eq!(reader.receive().await.unwrap()["event"], json!({"basket":"scored"}));
    assert_eq!(world.observe(2, score.clone()).await["duplicate"], true);
    assert_eq!(
        world.observe(2, basket("p2", "score")).await,
        error("invalid_basket_stage")
    );
    shutdown.send_replace(true);
    owner.await.unwrap().unwrap();

    let (_, saved) = Storage::open(directory.path()).unwrap();
    let snapshot = saved.snapshot();
    assert_eq!(snapshot["state"]["basket"], "scored");
    assert_eq!(snapshot["state"]["creatures"], initial["state"]["creatures"]);
    assert_eq!(snapshot["next"], json!({"p1":3,"p2":2}));
    assert!(matches!(saved.observe(2, &score), Ok(Outcome::Duplicate(3))));
    assert!(matches!(saved.observe(3, &score), Err("invalid_basket_stage")));
}

#[test]
fn solo_weaving_upgrades_a_legacy_save_and_survives_later_ball_plays() {
    let directory = tempfile::tempdir().unwrap();
    let file = directory.path().join("reedwake-v1.json");
    let Outcome::Accepted(next, _) = Save::default().observe(1, &chase()).unwrap() else {
        panic!()
    };
    let mut legacy = serde_json::to_value(next.as_ref()).unwrap();
    legacy["state"].as_object_mut().unwrap().remove("basket");
    fs::write(&file, legacy.to_string()).unwrap();

    let (storage, mut save) = Storage::open(directory.path()).unwrap();
    assert_eq!(save.snapshot()["state"]["basket"], "empty");
    assert!(matches!(save.observe(1, &chase()), Ok(Outcome::Duplicate(1))));
    for (sequence, play) in [
        (2, basket("p1", "gather")),
        (3, basket("p1", "weave")),
        (4, chase()),
        (5, basket("p1", "score")),
        (6, chase()),
    ] {
        let Outcome::Accepted(next, _) = save.observe(sequence, &play).unwrap() else {
            panic!()
        };
        storage.commit(&next).unwrap();
        save = Arc::unwrap_or_clone(next);
    }
    drop(storage);
    let (_, saved) = Storage::open(directory.path()).unwrap();
    assert_eq!(saved.snapshot()["state"]["basket"], "scored");
    assert_eq!(saved.snapshot()["state"]["creatures"], legacy["state"]["creatures"]);
}

#[test]
fn recovery_rejects_impossible_basket_progress() {
    let directory = tempfile::tempdir().unwrap();
    let file = directory.path().join("reedwake-v1.json");
    let Outcome::Accepted(next, _) = Save::default().observe(1, &basket("p1", "gather")).unwrap() else {
        panic!()
    };
    let mut corrupt = serde_json::to_value(next.as_ref()).unwrap();
    for stage in ["empty", "woven", "scored", "unknown"] {
        corrupt["state"]["basket"] = json!(stage);
        fs::write(&file, corrupt.to_string()).unwrap();
        assert!(Storage::open(directory.path()).is_err());
    }
    let Outcome::Accepted(next, _) = next.observe(1, &basket("p2", "weave")).unwrap() else {
        panic!()
    };
    let mut corrupt = serde_json::to_value(next.as_ref()).unwrap();
    for (first, second) in [
        ("weave", "gather"),
        ("gather", "gather"),
        ("weave", "weave"),
        ("gather", "score"),
    ] {
        corrupt["players"][0]["last"]["action"] = json!(first);
        corrupt["players"][1]["last"]["action"] = json!(second);
        fs::write(&file, corrupt.to_string()).unwrap();
        assert!(Storage::open(directory.path()).is_err());
    }
}

#[test]
fn shared_basket_recovers_when_play_replaces_both_receipts() {
    let directory = tempfile::tempdir().unwrap();
    let inspect: Play = serde_json::from_value(json!({
        "player":"p2","creature":"moss","action":"retrieve","response":"inspect"
    }))
    .unwrap();
    let mut save = Save::default();
    for (sequence, play, stage) in [
        (1, basket("p1", "gather"), "gathered"),
        (1, basket("p2", "weave"), "woven"),
        (2, inspect.clone(), "woven"),
        (3, basket("p2", "score"), "scored"),
        (4, inspect, "scored"),
        (2, chase(), "scored"),
    ] {
        let Outcome::Accepted(next, _) = save.observe(sequence, &play).unwrap() else {
            panic!()
        };
        let (storage, _) = Storage::open(directory.path()).unwrap();
        storage.commit(&next).unwrap();
        drop(storage);
        (_, save) = Storage::open(directory.path()).unwrap();
        assert_eq!(save.snapshot()["state"]["basket"], stage);
    }
    assert_eq!(save.snapshot()["state"]["creatures"][0]["bond"], 1);
    assert_eq!(save.snapshot()["state"]["creatures"][1]["bond"], 1);
}

#[test]
fn recovery_needs_room_for_weaving_between_the_gather_and_score() {
    let directory = tempfile::tempdir().unwrap();
    let mut save = Save::default();
    for (sequence, play) in [
        (1, chase()),
        (2, chase()),
        (3, basket("p1", "gather")),
        (1, basket("p2", "weave")),
    ] {
        let Outcome::Accepted(next, _) = save.observe(sequence, &play).unwrap() else {
            panic!()
        };
        save = Arc::unwrap_or_clone(next);
    }
    // A repeat at revision two cannot stand in for weaving after the gather at revision three.
    let mut corrupt = serde_json::to_value(save).unwrap();
    corrupt["state"]["basket"] = json!("scored");
    corrupt["players"][1]["last"]["action"] = json!("score");
    fs::write(directory.path().join("reedwake-v1.json"), corrupt.to_string()).unwrap();
    assert!(Storage::open(directory.path()).is_err());
}
