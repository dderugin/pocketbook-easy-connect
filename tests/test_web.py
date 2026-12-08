#!/usr/bin/env python3
"""Exercise the WEB tab, detached listener, and browser protocol together."""

from base64 import b64encode
import http.client
from io import BytesIO
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time
import unittest
from urllib.parse import quote, urlencode
from zipfile import ZipFile

CONTROLLER = Path(sys.argv.pop(1)).resolve()
UI = Path(sys.argv.pop(1)).resolve()


class WebTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="easy-connect-web-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.install = self.root / "install"
        self.install.mkdir()
        (self.install / "bin").mkdir()
        (self.install / "bin" / "easy-connect").symlink_to(CONTROLLER)
        self.share = self.root / "Storage"
        self.books = self.share / "Books & notes"
        self.books.mkdir(parents=True)
        self.state = self.share / "Private" / "Private state"
        self.state.mkdir(parents=True)
        (self.state / "secret").write_text("private")
        (self.share / "External").symlink_to(self.install, target_is_directory=True)
        (self.share / ".hidden").write_text("hidden")
        (self.share / "Empty").mkdir()
        self.filename = 'Čapek #100% "<book>".epub'
        self.contents = bytes(range(256)) * 300
        (self.books / self.filename).write_bytes(self.contents)
        with socket.socket() as listener:
            listener.bind(("127.0.0.1", 0))
            self.port = listener.getsockname()[1]
        (self.install / "easy-connect.conf").write_text(
            f"bind_address=127.0.0.1\nweb_port={self.port}\n"
            f"web_root={self.share}\nstate_dir={self.state}\n"
        )
        self.addCleanup(self.command, "background-stop", "web")

    def command(self, *args):
        return subprocess.run(
            [CONTROLLER, "--root", self.install, *args],
            capture_output=True, text=True, check=True, timeout=12,
        ).stdout

    def ui(self, *events, address="127.0.0.1", width=720, height=960):
        script = self.root / "events.txt"
        output = self.root / "screen.txt"
        script.write_text("\n".join((*events, f"text {output}")) + "\n")
        subprocess.run(
            [UI], capture_output=True, text=True, check=True, timeout=12,
            env=dict(os.environ, EC_UI_ROOT=str(self.install), EC_UI_EVENTS=str(script),
                     EC_UI_ADDRESS=address, EC_UI_WIDTH=str(width), EC_UI_HEIGHT=str(height),
                     EC_UI_CONTROLLER=str(CONTROLLER)),
        )
        return output.read_text()

    def request(self, method="GET", path="/", *, cookie=None, body=None, host=None, token=None,
                authorization=None):
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=5)
        headers = {}
        if host is not None:
            headers["Host"] = host
        if cookie is not None:
            headers["Cookie"] = cookie
        if token is not None:
            headers["X-Easy-Connect"] = token
        if authorization is not None:
            headers["Authorization"] = authorization
        try:
            connection.request(method, path, body=body, headers=headers)
            response = connection.getresponse()
            return response.status, dict(response.getheaders()), response.read()
        finally:
            connection.close()

    def test_settings_are_available_offline_and_back_returns_to_web(self):
        for width, height in ((600, 800), (1072, 1448), (1448, 1072)):
            with self.subTest(width=width, height=height):
                offline = self.ui("press web-tab", "press settings", "press web-basic",
                                  "press web-user", "key library", "back",
                                  address="", width=width, height=height)
                self.assertIn("Wi-Fi disconnected", offline)
                self.assertIn("Connect Wi-Fi", offline)
                self.assertIn("Username: library", offline)
                self.assertNotIn("WEB settings", offline)
                self.assertIn("web_user=library", (self.install / "easy-connect.conf").read_text())

    def test_main_button_connects_and_can_stop_after_network_loss(self):
        screen = self.ui("press web-tab", "press service-toggle", "network 127.0.0.1",
                         "wifi-result 0", address="")
        self.assertIn("Wi-Fi connected", screen)
        self.assertIn("Start WEB", screen)
        self.assertIn("web=0", self.command("background-status"))
        screen = self.ui("press web-tab", "press service-toggle", "network", "tick", "press service-toggle")
        self.assertIn("STOPPED", screen)
        self.assertIn("Connect Wi-Fi", screen)
        self.assertIn("web=0", self.command("background-status"))

    def test_browser_flow_and_service_lifecycle(self):
        screen = self.ui("press web-tab", "press settings", "press web-port", f"key {self.port}",
                         "press web-root", f"key {self.share}", "press done")
        self.assertIn("Browser file access", screen)
        self.assertIn("STOPPED", screen)
        self.assertIn(f"http://127.0.0.1:{self.port}/", screen)
        self.assertIn(str(self.share), screen)
        settings = (self.install / "easy-connect.conf").read_text()
        self.assertIn(f"# easy-connect:web_port={self.port}", settings)
        self.assertIn(f"# easy-connect:web_root={self.share}", settings)

        running = self.ui("press web-tab", "press service-toggle")
        self.assertIn("RUNNING", running)
        code = re.search(r"Access code: ([a-f0-9]{12})", running).group(1)
        self.assertIn(code, self.ui("press web-tab"))
        self.assertIn("web=", self.command("background-status"))

        folder = quote(self.books.name)
        file_path = f"{folder}/{quote(self.filename)}"
        status, _, page = self.request(path=f"/download/{file_path}")
        self.assertEqual(status, 200)
        self.assertIn(b"Access code", page)
        self.assertNotEqual(page, self.contents)
        self.assertEqual(self.request("POST", "/unlock", body="code=xxxxxxxxxxxx")[0], 403)

        status, headers, _ = self.request("POST", "/unlock", body=urlencode({"code": code.upper()}))
        self.assertEqual(status, 303)
        self.assertEqual(headers["Location"], "/")
        self.assertIn("HttpOnly; SameSite=Strict", headers["Set-Cookie"])
        cookie = headers["Set-Cookie"].split(";", 1)[0]
        self.assertNotIn(code, cookie)

        status, _, page = self.request(cookie=cookie)
        self.assertEqual(status, 200)
        self.assertIn(b"Books &amp; notes", page)
        write_token = re.search(rb'data-token="([0-9a-f]{32})"', page).group(1).decode()
        self.assertEqual(self.request("POST", "/mkdir/Protected", token=write_token)[0], 403)
        self.assertEqual(self.request("POST", "/mkdir/Protected", cookie=cookie, token=write_token)[0], 204)
        for hidden in (b"Private state", b"External", b".hidden"):
            self.assertNotIn(hidden, page)
        self.assertIn(b"This folder is empty", self.request(path="/files/Empty", cookie=cookie)[2])
        status, _, page = self.request(path=f"/files/{folder}", cookie=cookie)
        self.assertEqual(status, 200)
        self.assertIn(b'href="/">Storage', page)
        self.assertIn(b"&lt;book&gt;", page)

        status, headers, body = self.request(path=f"/download/{file_path}", cookie=cookie)
        self.assertEqual(status, 200)
        self.assertEqual(headers["Content-Type"], "application/octet-stream")
        self.assertIn(f"filename*=UTF-8''{quote(self.filename)}", headers["Content-Disposition"])
        self.assertEqual(body, self.contents)
        self.assertEqual(self.request("DELETE", f"/download/{file_path}", cookie=cookie)[0], 405)
        self.assertEqual(self.request(cookie=cookie, host="unrelated.example")[0], 400)
        for unavailable in ("/files/External", "/download/.hidden", "/files/Private/Private%20state"):
            self.assertEqual(self.request(path=unavailable, cookie=cookie)[0], 404)

        self.assertIn("STOPPED", self.ui("press web-tab", "press service-toggle"))
        with self.assertRaises(ConnectionRefusedError):
            self.request()
        restarted = self.ui("press web-tab", "press service-toggle")
        self.assertNotIn(code, restarted)
        self.assertIn(b"Access code", self.request(cookie=cookie)[2])

    def test_basic_auth_uses_credentials_set_in_the_web_tab(self):
        username = "my.reader"
        password = "Čapek:books on Wi-Fi"
        verifier = self.state / "web-password.hash"
        screen = self.ui("press web-tab", "press settings", "press web-basic")
        self.assertIn("Username: reader", screen)
        self.assertIn("Set password", screen)
        self.assertIn("STOPPED", self.ui("press web-tab", "press service-toggle", "cancel"))
        self.assertFalse(verifier.exists())
        self.assertIn("web=0", self.command("background-status"))

        screen = self.ui("press web-tab", "press settings", "press web-user", "key bad:name")
        self.assertIn("Use letters, numbers", screen)
        self.assertIn("Username: reader", screen)
        screen = self.ui("press web-tab", "press settings", "press web-user", f"key {username}",
                         "press web-set-password", f"key {password}", f"key {password}")
        self.assertIn(f"Username: {username}", screen)
        self.assertIn("Change password", screen)
        settings = (self.install / "easy-connect.conf").read_text()
        self.assertIn("web_auth=basic", settings)
        self.assertIn(f"web_user={username}", settings)
        self.assertNotIn(password, settings)
        self.assertTrue(verifier.read_text().startswith("ec1$"))
        self.assertNotIn(password, verifier.read_text())
        self.assertEqual(verifier.stat().st_mode & 0o777, 0o600)
        screen = self.ui("press web-tab", "press service-toggle", "press settings", "press web-user",
                         "key ignored", "press web-set-password", "press done")
        self.assertIn("RUNNING", screen)
        self.assertIn(f"Username: {username}", screen)

        def basic(user, secret):
            return "Basic " + b64encode(f"{user}:{secret}".encode()).decode()

        challenge = 'Basic realm="Easy Connect", charset="UTF-8"'
        for authorization in (None, "Bearer other", "Basic @@@=", basic("reader", password),
                              basic(username, "an incorrect password")):
            with self.subTest(got_credentials=authorization is not None):
                status, headers, _ = self.request(authorization=authorization)
                self.assertEqual(status, 401)
                self.assertEqual(headers["WWW-Authenticate"], challenge)

        authorization = basic(username, password)
        status, headers, page = self.request(authorization=authorization)
        self.assertEqual(status, 200)
        self.assertNotIn("WWW-Authenticate", headers)
        self.assertNotIn("Set-Cookie", headers)
        token = re.search(rb'data-token="([0-9a-f]{32})"', page).group(1).decode()
        self.assertEqual(self.request(path="/manage.js")[0], 401)
        self.assertEqual(self.request(path="/manage.js", authorization=authorization)[0], 200)
        filename = f"/download/{quote(self.books.name)}/{quote(self.filename)}"
        self.assertEqual(self.request(path=filename)[0], 401)
        self.assertEqual(self.request(path=filename, authorization=authorization)[2], self.contents)
        self.assertEqual(self.request("POST", "/mkdir/New", token=token)[0], 401)
        self.assertEqual(self.request("POST", "/mkdir/New", authorization=authorization)[0], 403)
        self.assertEqual(self.request("POST", "/mkdir/New", authorization=authorization, token=token)[0], 204)

        updated = "A replacement password"
        screen = self.ui("press web-tab", "press service-toggle", "press settings", "press web-set-password",
                         f"key {updated}", f"key {updated}", "press done", "press service-toggle")
        self.assertIn("RUNNING", screen)
        self.assertEqual(self.request(authorization=authorization)[0], 401)
        self.assertEqual(self.request(authorization=basic(username, updated))[0], 200)

    def test_file_management_without_authentication(self):
        screen = self.ui("press web-tab", "press settings", "press web-no-auth", "press done")
        self.assertIn("Anyone on this Wi-Fi can change shared files.", screen)
        self.assertIn("web_auth=none", (self.install / "easy-connect.conf").read_text())
        running = self.ui("press web-tab", "press service-toggle", "press settings", "press web-code", "press done")
        self.assertIn("RUNNING", running)
        self.assertNotIn("Access code:", running)
        status, _, page = self.request()
        self.assertEqual(status, 200)
        self.assertIn(b"Upload files", page)
        token = re.search(rb'data-token="([0-9a-f]{32})"', page).group(1).decode()
        self.assertEqual(self.request("POST", "/mkdir/MissingToken")[0], 403)

        def change(action, path, body=None, status=204):
            response = self.request("POST", f"/{action}/{path}", token=token, body=body)
            self.assertEqual(response[0], status, response[2])

        change("mkdir", "New%20books")
        change("mkdir", "New%20books/An%20empty%20folder")
        change("mkdir", "New%20books/Nested")
        change("upload", "New%20books/Nested/Novel.epub", self.contents)
        change("upload", "New%20books/Nested/zero.epub", b"")
        change("upload", "New%20books/Nested/Novel.epub", b"replacement", 409)
        change("rename", "New%20books/Nested/Novel.epub", "Čapek.epub".encode())
        change("rename", "New%20books/Nested/zero.epub", "Čapek.epub".encode(), 409)
        change("rename", "New%20books", b"Collection")
        status, headers, body = self.request(path="/archive/Collection")
        self.assertEqual(status, 200)
        self.assertIn("Collection.zip", headers["Content-Disposition"])
        with ZipFile(BytesIO(body)) as archive:
            self.assertIn("Collection/An empty folder/", archive.namelist())
            self.assertEqual(archive.read("Collection/Nested/Čapek.epub"), self.contents)
            self.assertEqual(archive.read("Collection/Nested/zero.epub"), b"")
        self.assertEqual(self.request(path="/download/Collection/Nested/%C4%8Capek.epub")[2],
                         self.contents)
        change("remove", "Collection/Nested/zero.epub")
        self.assertFalse((self.share / "Collection/Nested/zero.epub").exists())
        change("remove", "Collection")
        self.assertFalse((self.share / "Collection").exists())
        change("remove", "Private/Private%20state", status=403)
        (self.state.parent / "public.epub").write_bytes(b"keep")
        change("remove", "Private", status=403)
        change("rename", "Private", b"Moved", 403)
        self.assertEqual((self.state.parent / "public.epub").read_bytes(), b"keep")
        change("remove", "External", status=403)
        change("rename", quote(self.books.name), b"../elsewhere", 400)
        self.assertIsNotNone(self.state.joinpath("secret").read_text())
        self.assertTrue((self.share / "External").is_symlink())

        with socket.create_connection(("127.0.0.1", self.port), timeout=5) as interrupted:
            interrupted.sendall((f"POST /upload/incomplete.epub HTTP/1.1\r\n"
                                 f"Host: 127.0.0.1:{self.port}\r\n"
                                 f"X-Easy-Connect: {token}\r\n"
                                 "Content-Length: 100000\r\n\r\npartial").encode())
            deadline = time.monotonic() + 2
            while not list(self.share.glob(".ec-upload-*")) and time.monotonic() < deadline:
                time.sleep(0.01)
            self.assertTrue(list(self.share.glob(".ec-upload-*")))
            self.ui("press web-tab", "press service-toggle")
        self.assertFalse(list(self.share.glob(".ec-upload-*")))
        self.assertFalse((self.share / "incomplete.epub").exists())

        protected = self.ui("press web-tab", "press settings", "press web-code", "press done", "press service-toggle")
        self.assertIn("Access code:", protected)
        self.assertIn(b"Enter the access code", self.request()[2])
        self.assertEqual(self.request("POST", "/remove/Empty", token=token)[0], 403)
        self.assertTrue((self.share / "Empty").is_dir())


if __name__ == "__main__":
    unittest.main()
