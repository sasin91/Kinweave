use laravel::prelude::*;
use serde_json::json;

pub fn routes(route: &mut Router) {
    route.get("/version", async || Json(json!({ "laravel": laravel::VERSION })));
}

pub fn clearing(route: &mut Router) {
    use crate::http::handlers::clearing;
    route.get("/clearing", clearing::show);
    route.get("/metrics", clearing::metrics);
}
