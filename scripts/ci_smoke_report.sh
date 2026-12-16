#!/bin/bash
# After a smoke run on pi-port: keeps one GitHub issue open for as long as
# pi-port fails it. Smoke runs after the merge, not before, so nobody is
# looking at a pull request when it fails.
#
#   failed   opens the issue, or comments on the open one, with what failed and
#            what was merged since the last run that passed
#   ok       closes the open issue, if this run had every commit that failed (an
#            older nightly run does not) and ran the steps that failed (the run
#            after a merge has fewer than the nightly one: SCOPE)
#   other    (cancelled) does nothing
#
# SCOPE is what the run covered: 1 the missions, 2 also every multiplayer step,
# 3 also the "Exhaustive" ones.
#
# usage: scripts/ci_smoke_report.sh RESULT HEAD RUN_ID SCOPE [LAST_GREEN]
# Needs gh with issues:write (GH_TOKEN), GITHUB_REPOSITORY and the history.

set -euo pipefail

result="$1"
head="$2"
run="$3"
scope="$4"
green="${5:-}"
title="Smoke is failing on pi-port"
url="https://github.com/$GITHUB_REPOSITORY/actions/runs/$run"

# Only the workflow's own issue and comments: anyone can write here. (GitHub
# finds a bot's issues by its "[bot]" name only; "issue list" prints "app/...",
# which finds none, and a comment's author is the bare name.)
issue=$(gh issue list --state open --author 'github-actions[bot]' --limit 100 --json number,title \
    --jq "[.[] | select(.title == \"$title\")][0].number // empty")

case "$result" in
ok)
    [ -n "$issue" ] || { echo "passed, no issue open"; exit 0; }
    while read -r sha needs; do
        git merge-base --is-ancestor "$sha" "$head" 2>/dev/null ||
            { echo "passed, but without $sha, which failed: #$issue stays open"; exit 0; }
        [ "$scope" -ge "$needs" ] ||
            { echo "passed, but without the steps that failed on $sha: #$issue stays open"; exit 0; }
    done < <(gh issue view "$issue" --json body,comments --jq '.body, (.comments[]
             | select(.author.login == "github-actions") | .body)' |
             sed -n 's/.*<!-- smoke-failed: \([0-9a-f]\{40\}\) \([123]\) -->.*/\1 \2/p')
    gh issue close "$issue" --comment "Passed on ${head:0:8}: $url"
    ;;
failed)
    body=$(mktemp)
    trap 'rm -f "$body"' EXIT
    steps=$(gh run view "$run" --json jobs --jq '.jobs[] | select(.conclusion == "failure") | .name as $job
        | .steps[] | select(.conclusion == "failure") | "\($job): \(.name)"')
    needs=1
    if grep -q ': Multiplayer' <<<"$steps"; then needs=2; fi
    if grep -q ': Exhaustive' <<<"$steps"; then needs=3; fi
    # the short run has some multiplayer steps too, and so can show them fixed
    if [ "$needs" -gt "$scope" ]; then needs="$scope"; fi
    {
        echo "The smoke missions failed on ${head:0:8}: $url"
        echo
        echo "**What failed**"
        echo
        sed 's/^/- /' <<<"${steps:-see the run}"
        echo
        if [ -n "$steps" ] && ! grep -qE ': (Build|Smoke|Deterministic|Multiplayer|Exhaustive)' <<<"$steps"; then
            echo "Only setup steps failed, so no mission has shown a fault. Re-run those jobs first:"
            echo "\`gh run rerun $run --failed\`"
            echo
        fi
        if [ -n "$green" ]; then
            echo "**Merged since the last run that passed** (${green:0:8})"
            echo
            # no "@name" that would notify somebody
            git log -n 50 --first-parent --format='- %h %s' "$green..$head" | sed 's/@/(at)/g'
        else
            echo "No earlier run that passed was found."
        fi
        echo
        echo "Fix or revert the cause before anything else is merged. The next run that passes the same steps closes this issue."
        echo
        echo "<!-- smoke-failed: $head $needs -->"
    } >"$body"
    if [ -n "$issue" ]; then
        gh issue comment "$issue" --body-file "$body"
    else
        gh issue create --title "$title" --body-file "$body"
    fi
    ;;
*)
    echo "result '$result': nothing to report"
    ;;
esac
