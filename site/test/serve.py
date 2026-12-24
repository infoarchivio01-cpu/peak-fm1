"""A local server that answers byte ranges, as GitHub Pages does (a demo can then be entered at any point)."""
import http.server, os, re, sys
class H(http.server.SimpleHTTPRequestHandler):
    def send_head(self):
        m = re.match(r"bytes=(\d+)-(\d*)$", self.headers.get("Range", "")); p = self.translate_path(self.path)
        if not m or not os.path.isfile(p): return super().send_head()
        n = os.path.getsize(p); a = int(m[1]); b = min(int(m[2] or n - 1), n - 1); f = open(p, "rb"); f.seek(a); self.left = b - a + 1
        self.send_response(206); self.send_header("Content-Type", self.guess_type(p)); self.send_header("Accept-Ranges", "bytes")
        self.send_header("Content-Range", f"bytes {a}-{b}/{n}"); self.send_header("Content-Length", str(self.left)); self.end_headers(); return f
    def copyfile(self, src, dst):
        n = getattr(self, "left", None)
        try: dst.write(src.read(n) if n else src.read())
        except (BrokenPipeError, ConnectionResetError): pass
        self.left = None
    def log_message(self, *a): pass
os.chdir(sys.argv[1]); http.server.ThreadingHTTPServer(("127.0.0.1", int(os.environ.get("PORT", sys.argv[2]))), H).serve_forever()
