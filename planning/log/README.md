# Log

What was done, one file per branch, continuing the log in `../PROGRESS.md`
(which ends on 2026-12-15).

- **Name:** `YYYY-MM-DD-<branch>.md`, the date the branch's work was finished
  and the branch name with `/` as `-`: `2026-12-15-docs-progress-files.md`.
- **Content:** one or two lines, what changed and why, with the PR number once
  it is known. Detail belongs in commit messages and the PR.
- **Only your own file.** A file nobody else edits cannot conflict, which is
  the reason for this directory: nearly every sync of a PR branch used to
  conflict in the shared log.

Newest first: `ls -r planning/log`. All of it: `cat planning/log/2*.md`.
