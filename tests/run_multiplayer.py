"""Run two desktop players against a disposable loopback-only authority.

Pass --assault for a full attack from fog and --delay-ms 80 to add 80 ms
in each direction. The default smoke test exercises two short matches.
"""
import argparse
import asyncio
import subprocess
import sys

HIDDEN = getattr(subprocess, "CREATE_NO_WINDOW", 0)


async def delayed_copy(source, sink, delay):
    # Schedule each chunk once. Waiting an extra round trip per read would
    # reduce throughput and would not represent normal network latency.
    loop = asyncio.get_running_loop()
    pending = asyncio.Queue(maxsize=128)

    async def collect():
        while True:
            data = await source.read(65536)
            await pending.put((loop.time() + delay, data))
            if not data:
                return

    receiver = asyncio.create_task(collect())
    try:
        while True:
            due, data = await pending.get()
            await asyncio.sleep(max(0.0, due - loop.time()))
            if not data:
                return
            sink.write(data)
            await sink.drain()
    finally:
        receiver.cancel()
        await asyncio.gather(receiver, return_exceptions=True)


async def main(args):
    server = await asyncio.create_subprocess_exec(
        args.host, "--bind", "127.0.0.1", "--port", "0",
        stdout=asyncio.subprocess.PIPE, creationflags=HIDDEN)
    proxy = None
    client = None
    try:
        line = (await asyncio.wait_for(server.stdout.readline(), 15)).split()
        if not line or line[0] != b"TIDEFORGE_READY":
            raise RuntimeError("could not start PvP test server")
        host_port = port = int(line[1])
        if args.delay_ms:
            async def relay(local_in, local_out):
                remote_in, remote_out = await asyncio.open_connection("127.0.0.1", host_port)
                try:
                    seconds = args.delay_ms / 1000
                    await asyncio.gather(delayed_copy(local_in, remote_out, seconds),
                                         delayed_copy(remote_in, local_out, seconds))
                except ConnectionError:
                    pass
                finally:
                    remote_out.close()
                    local_out.close()

            proxy = await asyncio.start_server(relay, "127.0.0.1", 0)
            port = proxy.sockets[0].getsockname()[1]
        mode = ["--assault"] if args.assault else ["--large"] if args.large else []
        client = await asyncio.create_subprocess_exec(
            args.clients, f"ws://127.0.0.1:{port}/ws", *mode, creationflags=HIDDEN,
            stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.STDOUT)
        output, _ = await asyncio.wait_for(client.communicate(), 240 if args.assault else 90)
        sys.stdout.buffer.write(output)
        if client.returncode:
            raise SystemExit(client.returncode)
    finally:
        if proxy:
            proxy.close()
            await proxy.wait_closed()
        for process in (client, server):
            if process and process.returncode is None:
                process.terminate()
                await asyncio.wait_for(process.wait(), 6)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host")
    parser.add_argument("clients")
    parser.add_argument("--delay-ms", type=int, default=0)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--assault", action="store_true")
    group.add_argument("--large", action="store_true")
    asyncio.run(main(parser.parse_args()))
