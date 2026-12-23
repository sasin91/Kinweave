use std::{env, io, path::PathBuf, sync::Arc, time::Duration};

use app::world::World;
use tokio::net::TcpListener;
use tokio::signal::unix::{SignalKind, signal};
use tokio::sync::{Semaphore, watch};
use tokio::time::timeout;

const SESSIONS: u32 = 64;

#[tokio::main]
async fn main() -> Result<(), Box<dyn std::error::Error>> {
    let directory = env::var_os("KINWEAVE_DATA")
        .map(PathBuf::from)
        .unwrap_or_else(|| "storage/kinweave".into());
    let port = env::var("KINWEAVE_PORT")
        .unwrap_or_else(|_| "8787".into())
        .parse::<u16>()?;
    let (shutdown, mut stop) = watch::channel(false);
    let sessions = Arc::new(Semaphore::new(SESSIONS as usize));
    let (world, run) = World::open(&directory, stop.clone())?;
    let application = app::clearing(world, sessions.clone()).try_create()?;
    application
        .boot()
        .await
        .map_err(|error| io::Error::other(format!("Laravel boot failed: {error:?}")))?;
    let listener = TcpListener::bind(("127.0.0.1", port)).await?;
    let mut terminate = signal(SignalKind::terminate())?;
    let mut interrupt = signal(SignalKind::interrupt())?;
    println!("listening {}", listener.local_addr()?);
    let mut owner = tokio::spawn(run);
    let server = axum::serve(listener, application.into_router())
        .with_graceful_shutdown(async move {
            let _ = stop.changed().await;
        })
        .into_future();
    tokio::pin!(server);
    tokio::select! {
        result = &mut owner => {
            shutdown.send_replace(true);
            result??;
            return Err(io::Error::other("region stopped unexpectedly").into());
        }
        result = &mut server => {
            shutdown.send_replace(true);
            owner.await??;
            result?;
            return Err(io::Error::other("listener stopped unexpectedly").into());
        }
        _ = terminate.recv() => (),
        _ = interrupt.recv() => (),
    }
    shutdown.send_replace(true);
    owner.await??;
    timeout(Duration::from_secs(5), async {
        server.await?;
        let _drained = sessions.acquire_many(SESSIONS).await.map_err(io::Error::other)?;
        Ok::<_, io::Error>(())
    })
    .await??;
    Ok(())
}
