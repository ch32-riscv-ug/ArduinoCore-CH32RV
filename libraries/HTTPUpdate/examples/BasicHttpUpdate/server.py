#!/usr/bin/env python3
# en: Serves sketch.bin from this folder. Its version is the text in version.txt, sent as the ETag: a board
#     that asks with the same version (If-None-Match) gets 304.
# ja: このフォルダの sketch.bin を配る。版は version.txt の文字で、ETag として送る。同じ版で聞いてきた
#     ボード（If-None-Match）には 304 を返す。
import http.server
import pathlib

HERE = pathlib.Path(__file__).resolve().parent


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_GET(self):
        image = HERE / "sketch.bin"
        if self.path != "/sketch.bin" or not image.is_file():
            self.send_response(404)
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        tag = '"%s"' % (HERE / "version.txt").read_text().strip()
        if self.headers.get("If-None-Match") == tag:
            self.send_response(304)
            self.send_header("ETag", tag)
            self.end_headers()
            return
        data = image.read_bytes()
        self.send_response(200)
        self.send_header("ETag", tag)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)


http.server.ThreadingHTTPServer(("", 8000), Handler).serve_forever()
