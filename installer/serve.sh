#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Serves the installer page on this computer only and opens it.
# The page reads the images from release/ next to it. Stop it with Ctrl-C.
#
#   installer/serve.sh [port]

set -e
PORT="${1:-8765}"
ROOT="$(cd "$(dirname "$0")" && pwd)"
URL="http://127.0.0.1:${PORT}/"

if [ ! -d "$ROOT/release" ]; then
    echo "No release/ folder in $ROOT - copy the .uf2 images there first." >&2
fi

echo "PicoFace Installer: $URL  (Ctrl-C to stop)"
# Open the browser a moment after the server is up. 127.0.0.1 only: nothing
# outside this computer can reach it.
( sleep 1; command -v open >/dev/null 2>&1 && open "$URL" || xdg-open "$URL" 2>/dev/null || true ) &
cd "$ROOT"
# Cache-Control: no-store on every response, so a browser never shows an older
# copy of the page or the release/ listing after an image or card changes.
exec python3 -c '
import sys, http.server
class H(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()
http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1])), H).serve_forever()
' "$PORT"
