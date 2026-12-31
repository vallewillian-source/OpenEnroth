# Upstream sync

The fork keeps upstream history. Sync is always done by merge, never by rebase or squash.

## Rules

- Sync branch: `sync/upstream-AAAAMMDD`, created from `origin/master` of `vallewillian-source/OpenEnroth`.
- Open a PR from the sync branch to fork `master`. Close it with a merge commit.
- Do not squash a sync PR. Squash removes the ancestry link to upstream and brings the same conflicts back next week.
- Do not rebase a sync branch and never force-push `master`.
- Task branches may still be rebased onto `master`.
- Fork PR rules in `.claude/rules/fork.md` apply to the sync PR. Labels, draft and subagent review rounds from `.claude/CLAUDE.md` do not.

## Step by step

1. Fetch upstream and check the new base commit:

```sh
git fetch upstream
git log --oneline -1 upstream/master
```

2. Create the sync branch and merge upstream:

```sh
git switch -c sync/upstream-YYYYMMDD origin/master
git merge upstream/master
```

3. Resolve conflicts. Keep the hook code small and close to the upstream call site. Read [hooks.md](hooks.md) and check each hook after the merge.
4. Update submodules and check the main checkout stays clean:

```sh
git submodule update --init --recursive
git submodule status
```

5. Build the `OpenEnroth` target. The owner tests. Workers build only, unless the owner asks for a suite run. When the owner asks, run the test targets the build provides: `OpenEnroth_UnitTest`, `Run_GameTest_Headless_Parallel`, `Run_RetraceTest_Headless_Parallel` and `Run_IntegrationTest`. Compare the results with the previous run. Trace failures after an upstream change follow `HACKING.md`.
6. Measure the upstream diff on `master`:

```sh
git diff --numstat --diff-filter=MDR "$(git merge-base upstream/master master)" master
```

The filter lists only upstream files that this fork modified, deleted or renamed. New fork files are excluded. Add the totals to the history table below in the same PR.

7. Open the PR to fork `master` and close it with a merge commit.

## Diff limits

- Keep the modified upstream diff within 50 added lines and 12 files. This is the budget for the mod foundation.
- When a sync or a new feature would exceed it, first reduce the touched upstream files. Document the new total in the history table and the PR.
- If the diff passes 80 added lines, stop and ask the owner before merging. This is the abandonment limit recorded in the plan.

## History

| Date | Upstream base | Fork master | Upstream files | Added | Deleted | Notes |
|---|---|---|---|---|---|---|
| 2026-12-31 | `18ceb5465` | `4188aa34a` | 18 | 407 | 13 | Mods foundation T01-T05 touch 10 upstream files (+36 -1). The remaining files come from the high resolution scene layers PR #4 (`OpenGLRenderer.cpp` and related files), already on fork master before this document. |
