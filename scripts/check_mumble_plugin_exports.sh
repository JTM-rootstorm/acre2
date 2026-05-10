#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
  echo "Usage: $0 /path/to/acre2_mumble_plugin.so" >&2
  exit 2
fi

plugin="$1"
if [[ ! -f "$plugin" ]]; then
  echo "Plugin not found: $plugin" >&2
  exit 2
fi

symbols="$(nm -D --defined-only "$plugin" 2>/dev/null || true)"
if [[ -z "$symbols" ]]; then
  symbols="$(readelf -Ws "$plugin" 2>/dev/null || true)"
fi

required=(
  mumble_init
  mumble_shutdown
  mumble_getName
  mumble_getAPIVersion
  mumble_registerAPIFunctions
  mumble_releaseResource
  mumble_getFeatures
  mumble_onAudioSourceFetched
  mumble_onAudioOutputAboutToPlay
)

missing=0
for sym in "${required[@]}"; do
  if ! grep -qE "(^|[[:space:]])${sym}($|[[:space:]])" <<<"$symbols"; then
    echo "Missing required symbol: $sym" >&2
    missing=1
  fi
done

optional_positional=(
  mumble_initPositionalData
  mumble_fetchPositionalData
  mumble_shutdownPositionalData
  mumble_getPositionalDataContextPrefix
)

echo "Optional positional symbols:"
for sym in "${optional_positional[@]}"; do
  if grep -qE "(^|[[:space:]])${sym}($|[[:space:]])" <<<"$symbols"; then
    echo "  present: $sym"
  else
    echo "  absent:  $sym"
  fi
done

if [[ $missing -ne 0 ]]; then
  exit 1
fi

echo "Required Mumble plugin symbols are present in $plugin"
