use std::sync::Arc;
use std::time::Duration;

use axum::extract::ws::{Message, WebSocket, WebSocketUpgrade};
use axum::http::{HeaderMap, StatusCode, header};
use axum::response::{IntoResponse, Response};
use laravel::prelude::{Inject, Json};
use serde::Deserialize;
use serde_json::Value;
use tokio::sync::Semaphore;
use tokio::time::timeout;

use crate::world::{Metrics, World, domain::Play, error};

#[derive(Deserialize)]
#[serde(tag = "type", rename_all = "snake_case", deny_unknown_fields)]
enum Command {
    Sync {},
    Observe { sequence: u64, play: Play },
}

pub async fn metrics(world: Inject<World>) -> Json<Metrics> {
    Json(*world.metrics.borrow())
}

pub async fn show(
    world: Inject<World>,
    sessions: Inject<Arc<Semaphore>>,
    headers: HeaderMap,
    upgrade: WebSocketUpgrade,
) -> Response {
    // Unreal's Linux socket sets a loopback Origin. Browser WebSockets cannot add the custom header.
    if let Some(origin) = headers.get(header::ORIGIN)
        && (origin != "http://127.0.0.1" || !headers.get("x-kinweave-server").is_some_and(|v| v == "reedwake"))
    {
        return StatusCode::FORBIDDEN.into_response();
    }
    let Ok(permit) = Arc::clone(&sessions).try_acquire_owned() else {
        return StatusCode::SERVICE_UNAVAILABLE.into_response();
    };
    upgrade
        .max_message_size(2048)
        .max_frame_size(2048)
        .on_upgrade(move |socket| async move {
            let _permit = permit;
            let mut stop = world.stop.clone();
            if *stop.borrow() {
                return;
            }
            tokio::select! {
                _ = stop.changed() => (),
                _ = session(socket, &world) => (),
            }
        })
}

async fn session(mut socket: WebSocket, world: &World) {
    let mut updates = world.subscribe();
    if !send(&mut socket, updates.sync()).await {
        return;
    }
    loop {
        let response = tokio::select! {
            update = updates.receive() => match update {
                Some(frame) => frame,
                None => return,
            },
            incoming = socket.recv() => match incoming {
                Some(Ok(Message::Text(text))) => match serde_json::from_str::<Command>(&text) {
                    Ok(Command::Sync {}) => updates.sync(),
                    Ok(Command::Observe { sequence, play }) => world.observe(sequence, play).await,
                    Err(_) => error("invalid_command"),
                },
                Some(Ok(Message::Ping(_) | Message::Pong(_))) => continue,
                Some(Ok(Message::Binary(_))) => error("invalid_command"),
                _ => return,
            }
        };
        if !send(&mut socket, response).await {
            return;
        }
    }
}

async fn send(socket: &mut WebSocket, frame: Value) -> bool {
    let write = socket.send(Message::Text(frame.to_string().into()));
    matches!(timeout(Duration::from_secs(3), write).await, Ok(Ok(())))
}
