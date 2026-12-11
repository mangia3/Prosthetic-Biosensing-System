"""Exercise the USB HTTP API with a reconnectable serial fixture."""
from collections import deque
from http.server import ThreadingHTTPServer
import io
import json
from pathlib import Path
import sys
import threading
import time
import unittest
from unittest.mock import patch
from urllib.error import HTTPError
from urllib.request import Request, urlopen

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import dashboard_server
import serial
from usb_server import Bridge


class SerialFixture:
    def __init__(self):
        self.connected = True
        self.buffer = deque()
        self.boot = 1
        self.enabled = False
        self.commands = []

    def open(self, *_args, **_kwargs):
        if not self.connected:
            raise serial.SerialException("fixture unplugged")
        return self

    def __enter__(self):
        return self

    def __exit__(self, *_args):
        pass

    @property
    def in_waiting(self):
        return sum(map(len, self.buffer))

    def send(self, data):
        self.buffer.append((json.dumps(data) + "\n").encode())

    def read(self, _length):
        if not self.connected:
            raise serial.SerialException("fixture unplugged")
        if self.buffer:
            return self.buffer.popleft()
        time.sleep(0.01)
        return b""

    def snapshot(self):
        self.send({"sample":{"t":0.5,"boot":self.boot,"enabled":self.enabled,"autoProbe":True,"hz":2000},
                   "fast":[[1,0.48,5,155,150]], "simulated":""})

    def write(self, command):
        self.commands.append(command.strip())
        if command.strip()==b"@stream":
            self.buffer.append(b"[boot] fixture noise\n{truncated\n")
            self.snapshot()
        elif command.strip() != b"@keepalive":
            _, request, verb = command.split()
            self.enabled = verb == b"on"
            self.send({"reply":int(request),"code":200,
                       "data":{"ok":True} if verb==b"tare" else {"enabled":self.enabled}})
        return len(command)


class UsbApiTest(unittest.TestCase):
    def test_connection_commands_and_reconnect(self):
        fixture = SerialFixture()
        with ThreadingHTTPServer(("127.0.0.1",0), dashboard_server.BaseHTTPRequestHandler) as reservation:
            port = reservation.server_port
        servers = []
        ready = threading.Event()

        def build_server(address, handler):
            server = ThreadingHTTPServer(address, handler)
            servers.append(server)
            ready.set()
            return server

        def get(path, method="GET", body=None):
            try:
                with urlopen(Request(f"http://127.0.0.1:{port}{path}", data=body, method=method),
                             timeout=4) as response:
                    return response.status, json.load(response)
            except HTTPError as response:
                with response:
                    return response.code, json.load(response)

        def wait_for(predicate):
            for _ in range(160):
                if predicate():
                    return
                time.sleep(0.025)
            self.fail("USB fixture did not reach expected state")

        with patch("serial.Serial",fixture.open), patch.object(dashboard_server,"ThreadingHTTPServer",build_server):
            archive = io.StringIO()
            bridge = Bridge("fixture",archive)
            web = threading.Thread(target=dashboard_server.serve,args=(bridge,port),daemon=True)
            web.start()
            self.assertTrue(ready.wait(4))
            try:
                wait_for(lambda:get("/api/latest")[0]==200)
                self.assertEqual(get("/api/info")[1]["transport"],"usb")
                self.assertEqual(get("/api/fast?after=0")[1],[[1,0.48,5,155,150]])
                self.assertEqual(get("/api/history?after=0.5")[1],[])
                self.assertEqual(get("/api/excitation","PUT",b"on"),(200,{"enabled":True}))
                self.assertEqual(get("/api/fsr/tare","POST"),(200,{"ok":True}))
                fixture.connected = False
                wait_for(lambda:get("/api/latest")[0]==503)
                self.assertEqual(get("/api/fsr/tare","POST")[0],503)
                fixture.boot = 2
                fixture.connected = True
                wait_for(lambda:get("/api/latest")[1].get("boot")==2)
                history = get("/api/history")[1]
                self.assertEqual(len(history),1)
                self.assertEqual(history[0]["connection"],2)
                saved = [json.loads(line) for line in archive.getvalue().splitlines()]
                self.assertEqual([row["sample"]["connection"] for row in saved],[1,2])
                self.assertEqual([row["fast"][0][0] for row in saved],[1,1])
                self.assertEqual(get("/api/info")[1]["archivedPackets"],2)
            finally:
                servers[0].shutdown()
                web.join(4)


if __name__ == "__main__":
    unittest.main()
