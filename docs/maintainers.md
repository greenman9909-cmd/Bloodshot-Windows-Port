# Updating the engine source lock

Make a fresh materialization and edit that working engine, leaving its pinned upstream HEAD unchanged. In its local Git index, stage **only** the intended engine/test paths under `src/`, `docs/`, `scripts/` or `tools/`. Never stage either synthetic fixture from `src/examples/studies`, third-party kit assets, local logs or binaries. Review `git diff --cached --stat` and `git diff --cached <base>`; a new public path needs a rights and privacy review.

For each changed file relative to the upstream base, copy the exact staged bytes (obtainable via `git show :<path>`) into the same path here for `src/`, and below `overlay/` for everything else. Store the SHA-256 of those bytes in `source-lock.json.files`. Record the full staged tree from `git write-tree` as `candidate_tree`. The current materializer supports regular added or modified files only; deletion, mode changes and renames require explicit new handling. Keep the upstream base/tree and submodule pin consistent. Re-run the materializer to a new directory and check that its tree matches the one tested. Do not publish private development Git objects.

Record the hardware, adapter, sampling, cold/warm protocol, frame range, mean/peak decoded pixel differences and failures before marking an optimization measured.
