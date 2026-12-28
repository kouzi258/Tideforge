"""Optional end-to-end test: python smoke.py --exe ./TideforgeServer (requires aiohttp)."""
import argparse
import asyncio
import struct
import subprocess
from contextlib import AsyncExitStack

import aiohttp

VERSION = 0x54460101
CREATE, JOIN, RESUME, READY, INPUT, SAY, SURRENDER, LEAVE, PING = range(9)
ROOM, START, FRAME, TEXT, RESULT, ERROR, PONG, COUNTDOWN, WAITING = range(9, 18)


def pack(fmt, *values):
    return struct.pack("<" + fmt, *values)


def msg(kind, payload=b""):
    return pack("IB", VERSION, kind) + payload


def string(s):
    data = s.encode()
    return pack("I", len(data)) + data


async def read(ws, expected):
    for _ in range(300):
        data = await ws.receive_bytes(timeout=8)
        version, kind = struct.unpack_from("<IB", data)
        assert version == VERSION
        if kind == expected:
            return data[5:]
        assert kind != ERROR, (kind, data[5:])
    raise AssertionError("message missing")


async def run(base):
    async with aiohttp.ClientSession() as session, AsyncExitStack() as stack:
        async def connect():
            return await stack.enter_async_context(session.ws_connect(base + "/ws"))

        async with session.get(base + "/health") as r:
            assert r.status == 200 and (await r.json())["ok"]
        west, east, extra = await connect(), await connect(), await connect()
        await west.send_bytes(msg(CREATE, string("蓝方") + pack("BBi", 0, 0, 5000)))
        info = await read(west, ROOM)
        code = info[4:10].decode()
        join = msg(JOIN, string("红方") + pack("B", 1) + string(code))
        await east.send_bytes(join)
        token = (await read(east, ROOM))[14:46].decode()
        await extra.send_bytes(join)
        assert await read(extra, ERROR) == b"\2"
        await west.send_bytes(msg(SAY, string("侦察船已出港")))
        assert await read(east, TEXT) == pack("i", 0) + string("侦察船已出港")
        for ws in (west, east):
            await ws.send_bytes(msg(READY, b"\1"))
            await read(ws, ROOM)
        for ws in (west, east):
            await read(ws, COUNTDOWN)
            await read(ws, START)
            assert len(await read(ws, FRAME)) > 120

        def deploy(seq, unit):
            return msg(INPUT, pack("B7i4fBi", 2, seq, unit, 0, 0, -1, 0, 0, 900., 900., 0., 0., 0, 0))

        # The match starts with nine units per side. Try issuing a hostile
        # deployment first, then deploy both real bases and repeat an input.
        for ws, own, foe in ((west, 1, 10), (east, 10, 1)):
            await ws.send_bytes(deploy(1, foe))
            await ws.send_bytes(deploy(2, own))
            await ws.send_bytes(deploy(2, own))
        for ws in (west, east):
            feedback = []
            for _ in range(40):
                f = await read(ws, FRAME)
                ack, n = struct.unpack_from("<ii", f)
                feedback.extend(struct.unpack_from("<ii", f, 8 + i * 8) for i in range(n))
                if ack >= 2:
                    break
            assert ack == 2 and feedback == [(1, 0)], (ack, feedback)
        await east.close()
        await read(west, WAITING)
        resumed = await connect()
        await resumed.send_bytes(msg(RESUME, string(code) + string(token)))
        assert await read(resumed, START) == pack("iB", 2, 1)
        assert len(await read(resumed, FRAME)) > 120
        await read(west, FRAME)
        await resumed.send_bytes(msg(SURRENDER))
        assert await read(west, RESULT) == pack("iB", 0, 1)
        assert await read(resumed, RESULT) == pack("iB", 1, 1)
        # A broken transport can lose the last packet. A ticket reconnect
        # retrieves the same outcome after the live simulation is gone.
        await resumed.close()
        await read(west, ROOM)
        late = await connect()
        await late.send_bytes(msg(RESUME, string(code) + string(token)))
        assert await read(late, RESULT) == pack("iB", 1, 1)
        for ws in (west, late):
            await ws.send_bytes(msg(LEAVE))
        print("WebSocket match, seat validation, private chat, resume and result recovery passed")


def main():
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--exe")
    mode.add_argument("--url")
    args = parser.parse_args()
    proc = None
    try:
        if args.exe:
            proc = subprocess.Popen([args.exe, "--bind", "127.0.0.1", "--port", "0"],
                                    stdout=subprocess.PIPE, text=True,
                                    creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            line = proc.stdout.readline().split()
            assert line[0] == "TIDEFORGE_READY", line
            args.url = "http://127.0.0.1:" + line[1]
        asyncio.run(asyncio.wait_for(run(args.url.rstrip("/")), 40))
    finally:
        if proc:
            proc.terminate()
            proc.wait(timeout=6)


if __name__ == "__main__":
    main()
