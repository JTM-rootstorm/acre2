#!/usr/bin/env bash
set -euo pipefail

./scripts/local_linux_mumble_build.sh

plugin="$(find build/linux-mumble -type f \( -name "*mumble*.so" -o -name "acre2*.so" \) | head -n 1 || true)"
if [[ -z "$plugin" ]]; then
  echo "No plugin .so found after build" >&2
  exit 1
fi

./scripts/check_mumble_plugin_exports.sh "$plugin"

echo "Linkage:"
ldd "$plugin" || true

echo "Smoke OK: $plugin"
