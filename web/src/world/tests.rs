use std::fs;

use super::*;
use domain::{Action, Response};

fn chase() -> Play {
    Play {
        player: "p1".into(),
        creature: "pip".into(),
        action: Action::Throw,
        response: Response::Chase,
    }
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
