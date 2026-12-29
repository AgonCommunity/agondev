#!/usr/bin/env bash
set -euo pipefail

sudo apt-get update
sudo apt-get install -y curl python3 unzip

# Install the native prerelease before Make can fetch stable tools.
if [[ ${1:-} == --prerelease ]]; then
  ./get-tools.sh --prerelease
fi
make -j"$(nproc)"

for platform in Linux_aarch64 Darwin_arm64; do
  ./get-tools.sh "$@" "$platform"
  os=$(echo "${platform%_*}" | tr '[:upper:]' '[:lower:]')
  make package OS_NAME="$os" ARCH="${platform#*_}"
done
