#!/bin/bash
# Pushes symbols/*.zip to the private vault repo rv2-docs, 30-dev/crash-debug/<tag>/ (ADR 0051). CI only, on a v* tag.
# Usage: SYMBOLS_TOKEN=... packaging/store-symbols.sh <preset>   (token: fine-grained, Contents write on Hub-Tansky/rv2-docs only)
set -eo pipefail
preset=${1:?preset}
trap 'rm -rf "$RUNNER_TEMP/rv2-docs"' EXIT # its .git/config holds the token
# Windows can't write a vault note with : * ? " < > | in its name (ROBO-421): check out only this tag's folder, and
# core.protectNTFS=false lets the other names into the index. --no-cone: a cone also checks out the files of the parent folders
git clone --depth 1 --no-checkout -c core.protectNTFS=false \
	-c user.name=Hub-Tansky -c user.email=337104978+Hub-Tansky@users.noreply.github.com \
	"https://x-access-token:${SYMBOLS_TOKEN}@github.com/Hub-Tansky/rv2-docs.git" "$RUNNER_TEMP/rv2-docs"
cd "$RUNNER_TEMP/rv2-docs"
git sparse-checkout set --no-cone "30-dev/crash-debug/$GITHUB_REF_NAME/"
git checkout -q
mkdir -p "30-dev/crash-debug/$GITHUB_REF_NAME"
cp "$GITHUB_WORKSPACE"/symbols/*.zip "30-dev/crash-debug/$GITHUB_REF_NAME/"
git add "30-dev/crash-debug/$GITHUB_REF_NAME"
git commit -q -m "crash-debug: $preset symbols for $GITHUB_REF_NAME ($GITHUB_SHA)"
# The three platform builds push to the same branch: rebase onto whoever pushed first and try again
for _ in 1 2 3 4 5; do
	git push -q origin HEAD:main && exit 0
	git pull -q --rebase origin main
done
exit 1
