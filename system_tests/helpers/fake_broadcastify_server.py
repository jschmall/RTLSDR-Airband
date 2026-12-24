"""
fake_broadcastify_server.py — stand-in for the Broadcastify Calls upload API.

Implements the form-field style of
https://github.com/blantonl/bcfy-calls-upload/blob/main/upload-api.md: a POST that
registers a call and answers "0 <url>", and the PUT of the audio to that address.
Tests can replace any answer and add delays.
"""

from __future__ import annotations

import re
import threading
import time
from collections.abc import Callable
from dataclasses import dataclass
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from helpers.fake_rdio_scanner_server import _parse_multipart


@dataclass
class Upload:
    """One PUT request."""

    path: str
    content_type: str | None
    body: bytes
    received_at: float


@dataclass
class Registration:
    """One POST request that is not a credential check."""

    fields: dict[str, bytes]
    received_at: float


class FakeBroadcastifyServer:
    """Context manager wrapping a background HTTP server.

    on_register(n) returns the answer to registration number n (from 0), or None to
    accept it. on_upload(n) returns the HTTP status for PUT number n. Both can sleep:
    each request has its own thread.
    """

    def __init__(
        self,
        test_answer: str = "OK",
        on_register: Callable[[int], str | None] = lambda n: None,
        on_upload: Callable[[int], int] = lambda n: 200,
    ) -> None:
        self._lock = threading.Lock()
        self._checks: list[dict[str, bytes]] = []
        self._registrations: list[Registration] = []
        self._uploads: list[Upload] = []
        server = self

        class _Handler(BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def _answer(self, status: int, text: str) -> None:
                body = text.encode()
                try:
                    self.send_response(status)
                    self.send_header("Content-Type", "text/plain")
                    self.send_header("Content-Length", str(len(body)))
                    self.end_headers()
                    self.wfile.write(body)
                except OSError:
                    pass  # the client gave up, which some tests provoke

            def do_POST(self) -> None:  # noqa: N802 - stdlib method name
                body = self.rfile.read(int(self.headers.get("Content-Length", "0")))
                boundary = re.search(
                    r"boundary=([^;]+)", self.headers.get("Content-Type", "")
                )
                if self.path != "/call-upload" or not boundary:
                    self._answer(404, "")
                    return
                fields = _parse_multipart(body, boundary.group(1).encode())
                if fields.get("test") == b"1":
                    with server._lock:
                        server._checks.append(fields)
                    self._answer(200, test_answer)
                    return
                with server._lock:
                    number = len(server._registrations)
                    server._registrations.append(Registration(fields, time.time()))
                answer = on_register(number)
                if answer is None:
                    answer = (
                        f"0 http://127.0.0.1:{server.port}/audio/{number}?sig=a%2Fb"
                    )
                self._answer(200, answer)

            def do_PUT(self) -> None:  # noqa: N802 - stdlib method name
                body = self.rfile.read(int(self.headers.get("Content-Length", "0")))
                with server._lock:
                    number = len(server._uploads)
                    server._uploads.append(
                        Upload(
                            self.path,
                            self.headers.get("Content-Type"),
                            body,
                            time.time(),
                        )
                    )
                self._answer(on_upload(number), "")

            # pylint: disable-next=redefined-builtin
            def log_message(self, format: str, *args) -> None:
                pass

        self._httpd = ThreadingHTTPServer(("127.0.0.1", 0), _Handler)
        self._httpd.daemon_threads = True
        self._httpd.block_on_close = False
        self._thread = threading.Thread(target=self._httpd.serve_forever, daemon=True)

    @property
    def port(self) -> int:
        return self._httpd.server_address[1]

    @property
    def endpoint(self) -> str:
        return f"http://127.0.0.1:{self.port}/call-upload"

    @property
    def checks(self) -> list[dict[str, bytes]]:
        with self._lock:
            return list(self._checks)

    @property
    def registrations(self) -> list[Registration]:
        with self._lock:
            return list(self._registrations)

    @property
    def uploads(self) -> list[Upload]:
        with self._lock:
            return list(self._uploads)

    def __enter__(self) -> "FakeBroadcastifyServer":
        self._thread.start()
        return self

    def __exit__(self, *exc_info: object) -> None:
        self._httpd.shutdown()
        self._thread.join(timeout=5)
        self._httpd.server_close()
