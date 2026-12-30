# Contributing to Bloodshot — Improved Native Windows Port

Forks, experiments, bug reports and pull requests are welcome. Good contributions include a small redistributable scene, a concrete improvement or a repeatable failure.

1. Fork the repository, clone it and follow the [Windows build guide](docs/windows.md).
2. Branch from `main`. Prototype in the disposable materialized engine. To propose actual source changes, bring the changed source files back to their matching paths under the public `src/` overlay; never commit `.work/`, a whole runtime installation or private footage.
3. Keep the CPU reference and explicit backend selection. Avoid attributing GPU work from a compositor-only log. Include cold and warm timings separately and visual evidence for rendering changes.
4. For an engine change, update the source lock to your tested tree using [the maintainer workflow](docs/maintainers.md), then rematerialize and run the fixture. Document what you tested or could not test. For a docs-only change, use `python tools/materialize.py --check`.
5. Open a PR against `main`. Describe the scene, change, reproduction and limits. Contributions are submitted under the repository license; include upstream credit and license details for anything copied. Do not include secrets, private paths, film clips without redistribution rights, or unrelated binaries.

For a new idea, open a Discussion. For a bug or measured result, open an Issue. Funding is optional and never required to contribute.
