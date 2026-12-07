# Agent instructions

## Release documentation — mandatory

**Every new stable release must update the README.md Release history table, CHANGES.md, and
relevant release documentation. A release must not be considered complete until its public
documentation accurately reflects the published version.**

For each published stable tag:

- Add a Release history row in README.md (newest first): version, actual publication date,
  concise summary of the shipped changes, related issue numbers, a working link to the official
  release notes, and the supported platforms, in the table's existing style.
- Add the matching entry at the top of CHANGES.md.
- Keep `docs/releases/<tag>.md` (release-lineage branch) and the published GitHub release body
  consistent with both.
- Verify every release link resolves before calling the release complete.

The step-by-step procedure is `docs/agents/release.md` on the release-lineage branches
(`release/vX.Y.Z`); the documentation check above is part of its publish gate. Never advertise
unreleased work (for example the Issue #92 content-validation fix, currently on
`fix/issue-92-content-validation` as the v0.2.69 candidate, or experimental local multiplayer)
in public documentation.
