use laravel::foundation::ApplicationBuilder;
use laravel::{Application, inertia, model};

use crate::http::middleware::{HandleInertiaRequests, example_middleware};
use crate::models::User;
use crate::routes;

laravel::db::migrations!(fn migrations = "database/migrations");

pub fn configure() -> ApplicationBuilder {
    Application::configure()
        .with_migrations(migrations())
        .with_schema(laravel::db::schema!("database/schema"))
        .with_auth(|auth, _| {
            auth.session::<model::Users<User>>();
        })
        .with_routing(|routing, _| {
            routing
                .web(routes::web::routes)
                .api(routes::api::routes)
                .channels(routes::channels::routes)
                .health("/up");
        })
        .with_middleware(|middleware, _| {
            middleware.web(|web| {
                web.append(inertia::middleware(HandleInertiaRequests))
                    .append(example_middleware);
            });
        })
}

pub fn create() -> Application {
    configure().create()
}

pub fn clearing(world: crate::world::World, sessions: std::sync::Arc<tokio::sync::Semaphore>) -> ApplicationBuilder {
    Application::configure()
        .with_middleware(|middleware, _| {
            middleware.trust_hosts(["127.0.0.1"]);
        })
        .with_services(move |services| {
            services.instance(world).instance(sessions);
        })
        .with_routing(|routing, _| {
            routing.api(routes::api::clearing).health("/up");
        })
}
