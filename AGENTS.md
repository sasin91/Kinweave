# Working on Kinweave

Read [the roadmap](docs/roadmap.md) and [authority boundaries](docs/architecture.md) first. Keep each change small enough to demonstrate with two partners. Explain world, session and map decisions using CMaNGOS or TrinityCore parallels where useful. State where the analogy breaks down and why a different approach fits better.

- Preserve the Laravel Rust starter in `web/`. Follow [its instructions](web/AGENTS.md) there. Check version-matched docs and actual code before using framework APIs.
- The Unreal server owns real-time gameplay. Rust owns durable observations and profiles. Keep a single writer, bounded channels and idempotent retries. Update the contract and harness together.
- Give parallel contributors disjoint files and agree on the interface first. The lead integrates, reviews and reruns the checks in [README](README.md).
- Keep Linux builds reproducible. Report what actually ran, any failed checks and the remaining uncertainty. A headless test does not establish that an Unreal build works.
- Keep secrets, live saves, engine files and generated output out of Git. Do not publish, deploy, purchase assets or create remotes without authorization. Consult the owner before changing scope, game direction or stack.
