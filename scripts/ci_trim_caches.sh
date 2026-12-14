#!/bin/bash
# Deletes the compiler caches (ccache) in the repository's Actions cache that
# no run will restore again.
#
# hendrikmuhs/ccache-action saves under "ccache-<key>-<timestamp>" and a run
# restores the newest one of its key. Nothing removes the older ones: each
# push to pi-port added about 1.8 GB (five keys from ci.yml, three from
# smoke.yml), so six merges in a day went past the repository's 10 GB, and
# GitHub then evicts by last use, which can take the game data's cache.
#
# Kept: the newest KEEP caches of each key on each branch (two by default:
# a run that has started to download the older one still finds it).
# Deleted: the rest, and every ccache cache saved under a pull request's ref,
# since PR runs restore pi-port's caches and save none (ci.yml).
# Caches with other names (game data, downloads, SDL3, cppcheck, the fuzz
# corpus, 3rdparty) are never touched.
#
# Usage: ci_trim_caches.sh [--keep N] [--dry-run]     needs gh, GH_REPO, a token with actions: write
#        ci_trim_caches.sh [--keep N] --plan < list   list: id<TAB>key<TAB>ref<TAB>created_at per line;
#                                                     prints the ids it would delete (tests)

set -u
KEEP=2
MODE=delete
while [ $# -gt 0 ]; do
    case "$1" in
        --keep) KEEP="$2"; shift 2 ;;
        --dry-run) MODE=dry; shift ;;
        --plan) MODE=plan; shift ;;
        -h|--help) sed -n '2,21p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "ci_trim_caches: unknown argument '$1'" >&2; exit 2 ;;
    esac
done
case "$KEEP" in ''|*[!0-9]*|0) echo "ci_trim_caches: --keep needs a number above 0" >&2; exit 2 ;; esac

# stdin: id, key, ref, created_at. stdout: id, key, ref of each cache to delete.
plan() {
    # newest first within a branch and key; ISO timestamps sort as text
    awk -F'\t' '$2 ~ /^ccache-/' | sort -t "$(printf '\t')" -k4,4r | awk -F'\t' -v keep="$KEEP" '
        {
            if ($3 ~ /^refs\/pull\//) { print $1 "\t" $2 "\t" $3; next }
            group = $2
            sub(/-[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]T[0-9:.]*Z$/, "", group)
            if (++seen[$3 SUBSEP group] > keep) print $1 "\t" $2 "\t" $3
        }'
}

if [ "$MODE" = plan ]; then
    plan | cut -f1
    exit 0
fi

LIST=$(gh api "repos/{owner}/{repo}/actions/caches?per_page=100" --paginate \
    --jq '.actions_caches[] | [.id, .key, .ref, .created_at] | @tsv') || {
    echo "ci_trim_caches: could not list the caches" >&2; exit 1; }
DOOMED=$(printf '%s\n' "$LIST" | plan)
if [ -z "$DOOMED" ]; then
    echo "ci_trim_caches: nothing to delete"
    exit 0
fi
rv=0
while IFS="$(printf '\t')" read -r id key ref; do
    if [ "$MODE" = dry ]; then
        echo "would delete $key ($ref)"
    elif gh api -X DELETE "repos/{owner}/{repo}/actions/caches/$id" >/dev/null; then
        echo "deleted $key ($ref)"
    else
        # another run may have deleted it first: report, do not fail the rest
        echo "ci_trim_caches: could not delete $key ($ref)" >&2
        rv=1
    fi
done <<EOF
$DOOMED
EOF
exit $rv
