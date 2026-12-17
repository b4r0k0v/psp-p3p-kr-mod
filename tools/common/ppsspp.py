"""PPSSPP WebSocket transport and CPU resume helpers."""

import base64
import hashlib
import json
import os
import socket
import struct
import time


class Debugger:
    def __init__(self, host, port):
        self.host = host
        self.port = port

    def __enter__(self):
        self.socket = socket.create_connection((self.host, self.port), timeout=5)
        self.stream = self.socket.makefile('rb')
        try:
            key = base64.b64encode(os.urandom(16)).decode('ascii')
            expected = base64.b64encode(hashlib.sha1(
                (key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').encode('ascii')
            ).digest())
            self.socket.sendall(
                (f'GET /debugger HTTP/1.1\r\nHost: {self.host}:{self.port}\r\n'
                 'Upgrade: websocket\r\nConnection: Upgrade\r\n'
                 f'Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n').encode('ascii')
            )
            status = self.stream.readline(4096).split()
            headers = {}
            while line := self.stream.readline(4096):
                if line == b'\r\n':
                    break
                name, _, value = line.partition(b':')
                headers[name.lower()] = value.strip()
            if status[1:2] != [b'101'] or headers.get(b'sec-websocket-accept') != expected:
                raise RuntimeError('PPSSPP WebSocket handshake failed')
        except Exception:
            self.__exit__()
            raise
        self.ticket = 0
        return self

    def __exit__(self, *_):
        self.stream.close()
        self.socket.close()

    def send(self, payload, opcode=1):
        length = len(payload)
        if length < 126:
            header = bytes((128 | opcode, 128 | length))
        else:
            header = bytes((128 | opcode, 128 | 126)) + struct.pack('!H', length)
        mask = os.urandom(4)
        self.socket.sendall(header + mask + bytes(value ^ mask[i % 4] for i, value in enumerate(payload)))

    def read_exact(self, size):
        data = self.stream.read(size)
        if len(data) != size:
            raise RuntimeError('PPSSPP closed the WebSocket')
        return data

    def receive(self):
        fragments = bytearray()
        while True:
            flags, length = self.read_exact(2)
            if length & 128:
                raise RuntimeError('Unexpected masked WebSocket response')
            if length == 126:
                length = struct.unpack('!H', self.read_exact(2))[0]
            elif length == 127:
                length = struct.unpack('!Q', self.read_exact(8))[0]
            if length > 1024 * 1024:
                raise RuntimeError('Unexpectedly large WebSocket response')
            payload = self.read_exact(length)
            opcode = flags & 15
            if opcode == 9:
                self.send(payload, opcode=10)
            elif opcode == 8:
                raise RuntimeError('PPSSPP closed the WebSocket')
            elif opcode in (0, 1):
                fragments.extend(payload)
                if flags & 128:
                    return json.loads(fragments)

    def query(self, event, **fields):
        self.ticket += 1
        self.send(json.dumps(dict(event=event, ticket=self.ticket, **fields)).encode())
        while True:
            message = self.receive()
            if message.get('ticket') != self.ticket:
                continue
            if message.get('event') != event:
                raise RuntimeError(f'{event} failed: {message}')
            return message


def resume(debugger):
    debugger.send(b'{"event":"cpu.resume"}')


def verify_resumed(debugger):
    for _ in range(40):
        if not debugger.query('cpu.status')['stepping']:
            return
        time.sleep(0.025)
    raise RuntimeError('The debugger still reports a paused CPU')
