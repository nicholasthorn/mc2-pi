#!/usr/bin/env bash
# Keep the main checkout (the repository's first worktree) on the latest pi-port.
#
#   scripts/update_main_checkout.sh
#
# Claude Code runs this when a session starts (.claude/settings.json), because
# sessions read CLAUDE.md and the rules from the main checkout: on 2026-12-22 it
# was found 422 commits behind. It only ever fast-forwards. A checkout that is on
# another branch, has local commits, or has edits the update would touch is left
# as it is, and one line says so. It always exits 0, so it cannot stop a session.
#
# A usual run takes about two seconds. The hook's limit is ten minutes all the
# same: a large update killed part way leaves half its files and a stale lock.

remote=pi
branch=pi-port
upstream="refs/remotes/$remote/$branch"

say() { echo "main checkout: $*"; }

main="$(git worktree list --porcelain 2>/dev/null | sed -n '1s/^worktree //p' | tr -d '\r')"
[ -n "$main" ] || exit 0
# a clone without our remote (CI, a contributor) has nothing to follow
git -C "$main" remote get-url "$remote" >/dev/null 2>&1 || exit 0

fetched=1
GIT_TERMINAL_PROMPT=0 timeout 20 git -C "$main" fetch -q "$remote" "$branch" >/dev/null 2>&1 || fetched=0
git -C "$main" rev-parse -q --verify "$upstream" >/dev/null || exit 0
[ "$fetched" = 1 ] || say "could not fetch $remote, so it was compared with the last fetch"

current="$(git -C "$main" symbolic-ref -q --short HEAD)"
behind="$(git -C "$main" rev-list --count "HEAD..$upstream")"
ahead="$(git -C "$main" rev-list --count "$upstream..HEAD")"
[ "$behind" != 0 ] || exit 0

if [ "$current" != "$branch" ]; then
    why="it is on ${current:-no branch}, not $branch"
elif [ "$ahead" != 0 ]; then
    why="it has $ahead local commit(s) that are not on $remote"
elif git -C "$main" -c merge.autoStash=false merge -q --ff-only "$upstream" >/dev/null 2>&1; then
    say "updated by $behind commit(s) to $(git -C "$main" rev-parse --short HEAD)"
    exit 0
else
    why="uncommitted files are in the way, or another git command is running"
fi
say "NOT UPDATED, $behind commit(s) behind $remote/$branch: $why."
say "tell the user, and read CLAUDE.md and the rules with 'git show $remote/$branch:<path>' until it is updated."
exit 0
