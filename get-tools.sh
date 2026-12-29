#!/bin/sh
# Usage: ./get-tools.sh [--prerelease] [platform]
# --prerelease selects the newest published LLVM prerelease only.
# Requires curl, python3 and unzip. Run from any directory.
set -eu
cd -P "$(dirname "$0")"
llvm_channel=latest
if [ "${1:-}" = --prerelease ]; then
    llvm_channel=prerelease
    shift
fi
if [ "$#" -gt 1 ]; then
    echo "Usage: $0 [--prerelease] [platform]" >&2
    exit 1
fi
# An explicit platform installs tools for packaging without executing them.
case "${1:-}" in
    "") platform="$(uname -s)_$(uname -m)" ;;
    Linux_x86_64|Linux_aarch64|Darwin_arm64) platform=$1 ;;
    *) echo "Unsupported platform: $1" >&2; exit 1 ;;
esac
if [ -L release ] || [ -L release/bin ]; then
    echo "Refusing to replace tools through a symbolic link." >&2
    exit 1
fi
mkdir -p release
tmp=$(mktemp -d "$PWD/release/.tools.XXXXXXXX")
trap 'if [ ! -e "$tmp/old" ]; then rm -rf "$tmp"; else echo "Previous installation saved in $tmp/old" >&2; fi' EXIT
trap 'exit 1' HUP INT TERM
mkdir "$tmp/bin"

download() {
    repo=$1
    channel=${4:-latest}
    if [ "$channel" = prerelease ]; then
        label=prerelease
    else
        label="latest stable release"
    fi
    echo "Finding $repo $label for $platform..."
    url=$(python3 - "https://api.github.com/repos/AgonCommunity/$repo/releases" "$2" "$channel" "$tmp/tag" <<'PY'
import fnmatch, json, subprocess, sys

def fetch(url):
    return json.loads(subprocess.check_output(["curl", "-fsSL", "--retry", "3", url]))

endpoint, pattern, channel, tag_file = sys.argv[1:]
if channel == "latest":
    release = fetch(endpoint + "/latest")
else:
    candidates = []
    page = 1
    while True:
        releases = fetch(f"{endpoint}?per_page=100&page={page}")
        candidates.extend(r for r in releases if r["prerelease"] and not r["draft"])
        if len(releases) < 100:
            break
        page += 1
    if not candidates:
        sys.exit("No published LLVM prerelease found")
    release = max(candidates, key=lambda r: r["published_at"])

assets = release["assets"]
matches = [a["browser_download_url"] for a in assets
           if fnmatch.fnmatchcase(a["name"], pattern)]
if len(matches) != 1:
    sys.exit(f"Expected one asset matching {pattern}, found {len(matches)}")
with open(tag_file, "w") as f:
    print(release["tag_name"], file=f)
print(matches[0])
PY
    )
    read -r tag < "$tmp/tag"
    echo "Downloading $repo $label (tag $tag): ${url##*/}"
    curl -fsSL --retry 3 "$url" -o "$tmp/$3"
}

download agondev-tools "agondev-tools_${platform}.tar.gz" tools.tar.gz
download binutils-gdb "binutils_${platform}_*.tar.gz" binutils.tar.gz
download llvm-project "ez80-clang_${platform}_*.zip" llvm.zip "$llvm_channel"

# Flatten regular files and resolve tar hard links without extracting other paths.
python3 - "$tmp" <<'PY'
from pathlib import Path, PurePosixPath
import shutil, sys, tarfile
root = Path(sys.argv[1])
for archive in ("tools.tar.gz", "binutils.tar.gz"):
    count = 0
    with tarfile.open(root / archive) as tar:
        for member in tar:
            path = PurePosixPath(member.name)
            if path.name.startswith(".") or "__MACOSX" in path.parts:
                continue
            if archive == "binutils.tar.gz" and path.parent.name != "bin":
                continue
            if not (member.isfile() or member.islnk()):
                continue
            dest = root / "bin" / path.name
            with tar.extractfile(member) as src, dest.open("xb") as out:
                shutil.copyfileobj(src, out)
            dest.chmod(0o755)
            count += 1
    if not count:
        sys.exit(f"No tools found in {archive}")
PY
unzip -qjn "$tmp/llvm.zip" 'ez80-clang' 'ez80-link' -d "$tmp/bin"
chmod 755 "$tmp/bin/ez80-clang" "$tmp/bin/ez80-link"

# Replace the entire directory, including hidden files and stale subdirectories.
if [ -d release/bin ]; then mv release/bin "$tmp/old"; fi
if ! mv "$tmp/bin" release/bin; then
    if [ -d "$tmp/old" ]; then mv "$tmp/old" release/bin; fi
    exit 1
fi
rm -rf "$tmp/old"
echo "Installed tools in $PWD/release/bin"
