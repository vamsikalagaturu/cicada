#!/usr/bin/env bash
# Fetches the pinned third-party sources (platform/versions.sh) into thirdparty/, which git does not keep.
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
. "$HERE/versions.sh"
fetch_sources "$(cd "$HERE/.." && pwd)"
