#!/bin/sh
# Prints the text of a release: release/notes.sh v0.1.6
version=${1#v}
notes=$(awk -v version="$version" '/^## /{ found = ($2 == version); next } found' CHANGELOG.md)
if [ -z "$(printf %s "$notes" | tr -d '[:space:]')" ]; then
  echo "CHANGELOG.md has nothing about $version" >&2
  exit 1
fi
printf '%s\n\n' "$notes"
cat <<END
**To play:** unpack the whole archive, start a Virtual Terminal on the same CAN bus, then start \`AgIsoWolfenstein.exe\` on Windows, or \`./AgIsoWolfenstein\` in a terminal on Linux and macOS. The details are in \`readme.txt\`.

Only for a test bus or a virtual bus. Don't connect it to a tractor.
END
