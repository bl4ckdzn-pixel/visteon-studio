#!/bin/sh
# Offline only. Optional arguments are individual diagnostic CSV files.
set -eu
here=$(dirname "$0")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for test in live telemetry audio23 viewport23 touch23 climate23 klima33 extra23 trip23 direct23; do
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror "$here/test_$test.c" -o "$tmp/test_$test"
done
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror "$here/link23.c" "$here/test_link23.c" -o "$tmp/test_link23"
"$tmp/test_link23"
"${CC:-cc}" -std=gnu11 -Wall -Wextra -Werror "$here/test_vmf23_inspector.c" -o "$tmp/test_inspector"
"$tmp/test_inspector"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror "$here/test_exlap23.c" -lexpat -o "$tmp/test_exlap23"
"$tmp/test_exlap23" < "${VST_EXLAP_SAMPLE:-/dev/null}"
"$tmp/test_live"
"$tmp/test_audio23"
"$tmp/test_viewport23"
"$tmp/test_touch23"
"$tmp/test_climate23"
"$tmp/test_klima33" < "$here/fixtures/pq33_rx.crtd"
"$tmp/test_extra23"
"$tmp/test_trip23"
"$tmp/test_direct23" < "${VST_PQ527_SAMPLE:-/dev/null}"
if [ "$#" -gt 0 ]; then
    python3 "$here/replay.py" "$@" > "$tmp/readings"
    test -s "$tmp/readings" || { echo 'Nenhuma amostra selecionada.' >&2; exit 1; }
    "$tmp/test_telemetry" < "$tmp/readings"
else
    "$tmp/test_telemetry" </dev/null
fi
# OBD bridge: portable core against a synthetic car.
bridge=$(mktemp -d)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror "$(dirname "$0")/../jetta_bridge/test_bridge.c" -o "$bridge/test"
"$bridge/test"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror "$(dirname "$0")/../jetta_bridge/test_listen.c" -o "$bridge/listen"
"$bridge/listen"
rm -r "$bridge"
