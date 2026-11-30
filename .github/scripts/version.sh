#!/usr/bin/env bash
# The number in VERSION is the last recorded version. Each commit after the
# commit that set it adds 0.0.01. A version tag and ROBIX_VERSION win.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"

file_version() {
    tr -d '[:space:]' < "$root/VERSION"
}

version="$(file_version)"
if [[ -n "${ROBIX_VERSION:-}" ]]; then
    version="$ROBIX_VERSION"
elif [[ "${GITHUB_REF_TYPE:-}" == "tag" && "${GITHUB_REF_NAME:-}" == v* ]]; then
    version="${GITHUB_REF_NAME#v}"
elif git -C "$root" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    shallow="$(git -C "$root" rev-parse --is-shallow-repository 2>/dev/null || echo false)"
    if [[ "$shallow" == "true" ]]; then
        echo "error: a shallow checkout cannot number the Robix version" >&2
        exit 1
    fi
    committed="$(git -C "$root" show HEAD:VERSION 2>/dev/null | tr -d '[:space:]' || true)"
    if [[ -n "$committed" && "$version" == "$committed" ]]; then
        baseline="$(git -C "$root" log -1 --format=%H -- VERSION)"
        extra="$(git -C "$root" rev-list --count "${baseline}..HEAD")"
        if [[ "$version" =~ ^([0-9]+)\.([0-9]+)\.([0-9]+)$ ]]; then
            patch=$((10#${BASH_REMATCH[3]} + 10#$extra))
            printf -v patch '%02d' "$patch"
            version="${BASH_REMATCH[1]}.${BASH_REMATCH[2]}.${patch}"
        fi
    fi
fi

if [[ ! "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+([.-][0-9A-Za-z.]+)?$ ]]; then
    echo "error: invalid Robix version: ${version}" >&2
    exit 1
fi

printf '%s\n' "$version"
