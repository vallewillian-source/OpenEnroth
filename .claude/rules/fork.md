# Fork PR rules

These rules replace parts of `.claude/CLAUDE.md` for PRs against the fork `vallewillian-source/OpenEnroth`. A PR to `OpenEnroth/OpenEnroth` follows `.claude/CLAUDE.md` in full.

Replaced rules:

- **Labels:** Fork PRs use no labels. `🤖 Human Needed` and `🥺 Ready for Review` belong to upstream PRs only.
- **Draft:** Fork PRs are opened ready for review, not as drafts.
- **Review rounds:** Fork PRs do not run the subagent review rounds from `.claude/CLAUDE.md` (`code-review` and the review agents). The task flow handles review.

Still in force:

- Style, comments, doxygen blocks, naming and tests follow `.claude/CLAUDE.md` and `HACKING.md`.
- Commit messages and PR descriptions are in English and prose avoids semicolons.
- Never open PRs or issues in the upstream repository from fork work.

## Target game

- 1567 is the only target game of this fork. Deliveries, reviews, builds and owner tests use the Castelo and/or the island as appropriate for the change.
- Do not require running the original MM7, its shortcuts, its campaign, its interface or its saves. Do not require behavior parity with it.
- Do not create or maintain compatibility paths that exist only for the original game.
- Keep the MM7 assets in `~/Games/MM7` as a read-only archive for new assets and animations. Keep the formats, tools and resources that 1567 still uses.
- Preserve the owner saves, settings and existing files. This target rule replaces contrary requirements in upstream-oriented instructions for fork work.

Owner tests:

- The owner tests. Workers write code and build the `OpenEnroth` target only, then report the executable path and 2 to 5 test steps.
- Unless the owner asks, workers do not run test suites, `check_style`, `check_tidy`, sanitizers, new tests, baselines, screenshots or image comparisons.
- `docs/mods/` and `src/Mods/` work follows the same rule.
