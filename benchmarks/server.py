"""Run the actual Melody HTTP handler on IPv4 loopback, with bounded clients."""
from concurrent.futures import ThreadPoolExecutor
import argparse, json, os, socket, subprocess, time
from pathlib import Path
import psutil

parser = argparse.ArgumentParser()
parser.add_argument("--count", type=int, default=100_000)
parser.add_argument("--clients", type=int, default=4)
args = parser.parse_args()
host = "127.0.0.1"
with socket.socket() as sock:
    sock.bind((host, 0))
    port = sock.getsockname()[1]
exe = Path("build") / ("melody.exe" if os.name == "nt" else "melody")
server = subprocess.Popen([exe, "examples/draft/server.mdy", "--port", str(port),
                           "--limit", str(args.count + 1)])
process = psutil.Process(server.pid)
req = b"POST /api/metrics HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\nContent-Length: 5\r\n\r\nhello"


def measure(count):
    elapsed = []
    for i in range(count):
        start = time.perf_counter()
        with socket.create_connection((host, port), timeout=6) as client:
            client.sendall(req)
            chunks = []
            while data := client.recv(4096):
                chunks.append(data)
        header, body = b"".join(chunks).split(b"\r\n\r\n", 1)
        if b"200 OK" not in header or json.loads(body) != {"words": 1, "bytes": 5, "seconds": 1}:
            raise RuntimeError((header, body))
        elapsed.append((time.perf_counter() - start) * 1000)
    return elapsed


try:
    for i in range(100):
        try:
            measure(1)
            break
        except ConnectionRefusedError:
            if server.poll() is not None:
                raise
            time.sleep(.025)
    timings = []
    samples = []
    started = time.perf_counter()
    with ThreadPoolExecutor(max_workers=args.clients) as pool:
        while len(timings) < args.count:
            remaining = min(args.count-len(timings), 5000)
            sizes = [remaining//args.clients + (i < remaining%args.clients) for i in range(args.clients)]
            for batch in pool.map(measure, sizes):
                timings.extend(batch)
            if server.poll() is None:
                samples.append(round(process.memory_info().rss/1048576, 2))
                print(len(timings), samples[-1], "MiB", flush=True)
    duration = time.perf_counter()-started
    if server.wait(timeout=10) != 0:
        raise RuntimeError("server failed")
    timings.sort()
    print(json.dumps(dict(count=len(timings), clients=args.clients, per_second=round(args.count/duration,2),
                          ms={p:round(timings[int((args.count-1)*p/100)],3) for p in [50,95,99]},
                          sampled_RSS_MiB=samples)))
finally:
    if server.poll() is None:
        server.terminate()
        server.wait()
