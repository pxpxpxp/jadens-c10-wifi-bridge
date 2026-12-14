"""Serve the bundled setup locally for Chrome or Edge; no extra packages."""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

if __name__ == "__main__":
    docs = Path(__file__).resolve().parent / "docs"
    handler = partial(SimpleHTTPRequestHandler, directory=str(docs))
    with ThreadingHTTPServer(("127.0.0.1", 8765), handler) as server:
        print("Open http://127.0.0.1:8765/setup/ in desktop Chrome or Edge.", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
