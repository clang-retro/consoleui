#!/bin/sh
# Get magiblot/tvision at the commit that tvision/clang-retro.patch is for.
#
#   tools/fetch-tvision.sh DIR
#
# DIR must not exist. The script makes it and puts the checkout in it.
set -e
dir=${1:?usage: fetch-tvision.sh DIR}
# The commit of magiblot/tvision. Change tvision/README.md and
# tvision/clang-retro.patch when you change it.
TVISION_REPO=${TVISION_REPO:-https://github.com/magiblot/tvision}
TVISION_SHA=b5fc1e50dcc2da062d72f43eb3662894d25aaf30
git init -q "$dir"
git -C "$dir" fetch -q --depth 1 "$TVISION_REPO" "$TVISION_SHA"
git -C "$dir" checkout -q FETCH_HEAD
echo "magiblot/tvision $TVISION_SHA is in $dir"
