#!/bin/bash
# Prints the newest commit in HEAD's history that a workflow passed on, from
# its runs on BRANCH; prints nothing if there is none among the last 50.
# A run that had nothing to do passes too, so use it only where every run on
# the branch does the work (smoke.yml on pi-port).
#
# Reads the GitHub API through gh (GH_TOKEN, and GH_REPO outside a checkout).
#
# usage: scripts/ci_last_green.sh WORKFLOW BRANCH HEAD

workflow="$1"
branch="$2"
head="$3"

gh run list --workflow "$workflow" --branch "$branch" --status success --limit 50 \
    --json headSha,event --jq '.[] | select(.event != "pull_request") | .headSha' 2>/dev/null |
{
    best=""
    while read -r sha; do
        git merge-base --is-ancestor "$sha" "$head" 2>/dev/null || continue
        # Runs are listed by start time; a re-run of an old one can come first.
        if [ -z "$best" ] || git merge-base --is-ancestor "$best" "$sha"; then best="$sha"; fi
    done
    [ -z "$best" ] || echo "$best"
}
exit 0
