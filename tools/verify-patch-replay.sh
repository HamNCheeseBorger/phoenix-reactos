#!/bin/bash
# Check that the ordered harness patches reproduce an expected ReactOS tree.
# Uses a separate temporary Git index: does not modify source HEAD, the
# current index, or the working tree. An expected tree ID is not a commit ID.
set -euo pipefail
cd "$(dirname "$0")/.."
base=f931465ce595b06cf24fc3134450cabfffc6bfc9
if [[ $# != 1 ]]; then echo "Usage: bash tools/verify-patch-replay.sh EXPECTED_SOURCE_TREE_SHA" >&2; exit 2; fi
expected="$1"
[[ "$expected" =~ ^[0-9a-f]{40}$ ]] || { echo "Expected a 40-digit tree SHA" >&2; exit 2; }
git -C source cat-file -e "$base^{commit}"
mkdir -p lab
tmp=$(mktemp -d "$PWD/lab/patch-replay-XXXXXXXX")
trap 'rm -f "$tmp/index" "$tmp/index.lock"; rmdir "$tmp"' EXIT
export GIT_INDEX_FILE="$tmp/index"
git -C source read-tree "$base"
shopt -s nullglob
count=0
for patch in "$PWD"/patches/[0-9][0-9][0-9][0-9]-*.patch; do
    git -C source apply --cached --check "$patch"
    git -C source apply --cached "$patch"
    count=$((count+1))
    printf 'Applied %s\n' "$(basename "$patch")"
done
((count > 0)) || { echo "No numbered patches found" >&2; exit 2; }
actual=$(git -C source write-tree)
printf 'Replayed source tree: %s\nExpected source tree: %s\n' "$actual" "$expected"
test "$actual" = "$expected"
echo "MATCH: ordered patch sequence reconstructs exact source tree"
