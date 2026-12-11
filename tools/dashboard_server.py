"""Local HTTP API shared by the USB bridge and dashboard simulator."""
import json
import math
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

INDEX = Path(__file__).resolve().parents[1] / "web" / "index.html"


def serve(backend, port):
    class Handler(BaseHTTPRequestHandler):
        def respond(self, code, data, content_type="application/json"):
            body = json.dumps(data, allow_nan=False).encode() if content_type == "application/json" else data
            self.send_response(code)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            url = urlsplit(self.path)
            if url.path == "/":
                self.respond(200, INDEX.read_bytes(), "text/html; charset=utf-8")
                return
            try:
                after = float(parse_qs(url.query).get("after", [-1])[0])
                if not math.isfinite(after):
                    raise ValueError
            except ValueError:
                self.respond(400, {"error": "Invalid cursor"})
                return
            self.respond(*backend.get(url.path, after))

        def control(self):
            # Loopback only. Reject cross-origin browser access to hardware controls.
            origin = self.headers.get("Origin")
            host = self.headers.get("Host")
            if host not in {f"localhost:{port}", f"127.0.0.1:{port}"} or (
                origin and origin != f"http://{host}"
            ):
                self.respond(403, {"error": "Use the local dashboard to control the device."})
                return
            if self.command == "POST" and self.path == "/api/playback" and hasattr(backend,"playback"):
                length = self.headers.get("Content-Length","")
                body = self.rfile.read(int(length)).decode("ascii",errors="replace") if length.isdecimal() and 0<int(length)<=16 else ""
                if body in ("pause","resume"):
                    self.respond(*backend.playback(body))
                    return
                try:
                    step = float(body)
                    if not 0<step<=20:
                        raise ValueError
                except ValueError:
                    self.respond(400,{"error":"Use pause, resume, or a step in (0,20] seconds"})
                    return
                self.respond(*backend.playback(step))
            elif self.command == "POST" and self.path == "/api/fsr/tare":
                self.respond(*backend.control("tare"))
            elif self.command == "PUT" and self.path == "/api/excitation":
                length = self.headers.get("Content-Length")
                mode = self.rfile.read(int(length)) if length in {"2", "3"} else b""
                if mode in (b"on", b"off"):
                    self.respond(*backend.control(mode.decode()))
                else:
                    self.respond(400, {"error": "Expected on or off."})
            else:
                self.respond(404, {"error": "Unknown control."})

        do_PUT = do_POST = control

        def log_message(self, *_args):
            pass

    print(f"Dashboard at http://localhost:{port}/", flush=True)
    with ThreadingHTTPServer(("127.0.0.1", port), Handler) as server:
        server.serve_forever()
