#!/bin/sh
# Makes a release of the last commit, if every test of it on GitHub has passed. If not, it does
# nothing.
# usage: make_release.sh VERSION     such as v1.2
# Needs gh.
set -e
version=$1
commit=$(git rev-parse HEAD)

case $version in
v[0-9]*) ;;
*)
    echo "usage: make_release.sh VERSION, such as v1.2"
    exit 1
    ;;
esac
if [ -n "$(git status --porcelain)" ]; then
    echo "Something isn't committed."
    exit 1
fi
result=$(gh run list --workflow build.yml --commit "$commit" --event push --limit 1 \
    --json status,conclusion --jq '.[0] | select(.) | .status + " " + .conclusion')
if [ "$result" != "completed success" ]; then
    echo "The tests of this commit haven't passed: ${result:-it isn't on GitHub}"
    exit 1
fi
git tag "$version" "$commit"
git push origin "$version"
