#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
fetch() {
  dest="$1"; url="$2"; revision="$3"
  if [ ! -d "$dest/.git" ]; then
    test ! -e "$dest"
    git init "$dest"
    git -C "$dest" remote add origin "$url"
  fi
  if [ -n "$(git -C "$dest" status --porcelain)" ]; then
    echo "Refusing to change modified dependency: $dest" >&2; exit 1
  fi
  git -C "$dest" fetch --depth 1 origin "$revision"
  git -C "$dest" checkout --detach FETCH_HEAD
  test "$(git -C "$dest" rev-parse HEAD)" = "$revision"
}
fetch MacKernelSDK https://github.com/acidanthera/MacKernelSDK.git 3f750085caa17ec3a7880f11c11bf4f48cd6a164
