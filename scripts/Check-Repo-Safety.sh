#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

FORBIDDEN='(^|/)(generated|runtime-data|roms|dist|build[^/]*)/|\.(z64|n64|v64|rom|elf|p12|cer|mobileprovision)$'
RELEASE_FILES="$( { git ls-files; git ls-files --others --exclude-standard; } | sort -u)"
BAD_WORKING_TREE="$(printf '%s\n' "$RELEASE_FILES" | grep -Ei "$FORBIDDEN" || true)"
if [[ -n "$BAD_WORKING_TREE" ]]; then
    echo "Forbidden files are present in the release tree:" >&2
    echo "$BAD_WORKING_TREE" >&2
    exit 1
fi

BAD_HISTORY="$(git rev-list --objects --all | cut -d' ' -f2- | grep -Ei "$FORBIDDEN" || true)"
if [[ -n "$BAD_HISTORY" ]]; then
    echo "Forbidden paths exist in Git history:" >&2
    echo "$BAD_HISTORY" >&2
    exit 1
fi

while IFS= read -r file; do
    [[ -f "$file" ]] || continue
    size="$(stat -f '%z' "$file" 2>/dev/null || stat -c '%s' "$file")"
    [[ "$size" == "33554432" ]] || continue
    hash="$(shasum "$file" | awk '{print tolower($1)}')"
    case "$hash" in
        166eda1c05670d337e2c3f15a5db528ae1e5d6e3|1159bd56730094bfc71be30113e1cfc8bacf34f3)
            echo "A supported game ROM is tracked: $file" >&2
            exit 1
            ;;
    esac
done <<< "$RELEASE_FILES"

echo "Repository safety audit passed."
echo "  Release-tree files checked: $(printf '%s\n' "$RELEASE_FILES" | wc -l | tr -d ' ')"
echo "  ROMs, private build products, credentials, and release artifacts: absent"
