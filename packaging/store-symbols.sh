#!/bin/bash
# Pushes symbols/*.zip to the private vault repo rv2-docs, 30-dev/crash-debug/<tag>/ (ADR 0051). CI only, on a v* tag.
# Usage: SYMBOLS_TOKEN=... packaging/store-symbols.sh <preset>   (token: fine-grained, Contents write on Hub-Tansky/rv2-docs only)
set -eo pipefail
preset=${1:?preset}
trap 'rm -rf "$RUNNER_TEMP/rv2-docs"' EXIT # its .git/config holds the token
git clone --depth 1 "https://x-access-token:${SYMBOLS_TOKEN}@github.com/Hub-Tansky/rv2-docs.git" "$RUNNER_TEMP/rv2-docs"
cd "$RUNNER_TEMP/rv2-docs"
mkdir -p "30-dev/crash-debug/$GITHUB_REF_NAME"
cp "$GITHUB_WORKSPACE"/symbols/*.zip "30-dev/crash-debug/$GITHUB_REF_NAME/"
git add 30-dev/crash-debug
git -c user.name=Hub-Tansky -c user.email=337104978+Hub-Tansky@users.noreply.github.com \
	commit -q -m "crash-debug: $preset symbols for $GITHUB_REF_NAME ($GITHUB_SHA)"
# The three platform builds push to the same branch: rebase onto whoever pushed first and try again
for _ in 1 2 3 4 5; do
	git push -q origin HEAD:main && exit 0
	git pull -q --rebase origin main
done
exit 1
