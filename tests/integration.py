"""Offline integration tests. Run 'python tests/integration.py' from the root."""
from http.client import HTTPConnection
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import threading
import time
import unittest

suffix = ".exe" if os.name == "nt" else ""
melody = Path("build").resolve() / ("melody" + suffix)
host = "127.0.0.1"


def run(*args, data="", check=True):
    return subprocess.run(args, input=data, capture_output=True, text=True, timeout=15, check=check)


class Integration(unittest.TestCase):
    def test_native(self):
        cases = [
            ("examples/typed.mdy", "", "Melody 6 4.5 16 6 true\n32"),
            ("examples/native.mdy", "", "Primes up to 1000: 168"),
            ("benchmarks/checksum.mdy", "150000\n", "1253549989"),
            ("tests/fixtures/numbers.mdy", "", "720 16 -2 -1"),
        ]
        with tempfile.TemporaryDirectory(dir="build") as temp:
            binary = Path(temp).resolve() / ("native test" + suffix)
            for source, data, expected in cases:
                with self.subTest(source=source):
                    self.assertEqual(run(melody, source, data=data).stdout.strip(), expected)
                    run(melody, "build", source, "-o", binary)
                    self.assertEqual(run(binary, data=data).stdout.strip(), expected)
            for code in ["let x: int = 1.2", "x = missing", "if (true) { x = 3 } print(x)",
                         "fn f(n) {return n} print(f())", "print([1,2])"]:
                source = Path(temp) / "unsupported.mdy"
                source.write_text(code)
                failed = run(melody, "build", source, "-o", binary, check=False)
                self.assertNotEqual(failed.returncode, 0)
                self.assertIn("Native build, line", failed.stderr)
            self.assertEqual(run(binary).stdout.strip(), cases[-1][2])

    def test_locations(self):
        with tempfile.TemporaryDirectory(dir="build") as temp:
            source = Path(temp) / "location.mdy"
            for code in ['    import("./missing.mdy")', '    len()']:
                source.write_text("\n"+code)
                result = run(melody, source, check=False)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("location.mdy:2:5", result.stderr)

    def test_offline(self):
        with tempfile.TemporaryDirectory(dir="build") as temp:
            project = Path(temp) / "clean"
            shutil.copytree("examples/offline", project)
            command = [melody, "tools/packages.mdy", "--project", project]
            self.assertIn("Verified 1", run(*command).stdout)
            self.assertEqual(run(melody, project/"main.mdy").stdout.strip(), "25")
            pkg = project/"melody_modules"/"temperature"
            (pkg/"main.mdy").write_text("return {}")
            self.assertNotEqual(run(*command,check=False).returncode,0)
            (pkg/"melody.json").write_text('{"name":"temperature","version":"2.0.0"}')
            self.assertNotEqual(run(*command,"--lock",check=False).returncode,0)

    def test_checker_and_debugger(self):
        result = run(melody,"check","tests/fixtures/invalid_types.mdy",check=False)
        self.assertNotEqual(result.returncode,0)
        self.assertIn("invalid_types.mdy:3:7",result.stderr)
        self.assertIn("inferred string",result.stderr)
        self.assertIn("expects 1 argument",result.stderr)
        run(melody,"check","examples/application.mdy")
        result=run(melody,"debug","tests/fixtures/debug.mdy",data="s\np answer\ns\np answer\nc\n")
        self.assertIn("debug> 21",result.stderr)
        self.assertIn("debug> 42",result.stderr)

    def test_compiled_application(self):
        with tempfile.TemporaryDirectory(dir="build") as temp:
            folder=Path(temp).resolve()
            binary=folder/("app test"+suffix)
            (folder/"build").mkdir()
            for case, expected in [("application","Melody ready 42"),("ml/tensor","XOR predictions [0, 1, 1, 0]")]:
                source="examples/"+case+".mdy"
                self.assertEqual(run(melody,source).stdout.strip(),expected)
                proc=subprocess.run([melody,"build",source,"-o",binary,"--app"],
                                    capture_output=True,text=True,timeout=120)
                self.assertEqual(proc.returncode,0,proc.stderr)
                result=subprocess.run([binary],cwd=folder,capture_output=True,text=True,timeout=30)
                self.assertEqual(result.returncode,0,result.stderr)
                self.assertEqual(result.stdout.strip(),expected)
            self.assertTrue((folder/"build"/"xor.json").is_file())

    def test_repl_function_lifetime(self):
        result = run(melody, "repl", data="fn twice(n) {return n*2}\nprint(twice(21))\nexit\n")
        self.assertIn("42", result.stdout)

    def test_web(self):
        with socket.socket() as reservation:
            reservation.bind((host, 0))
            port = reservation.getsockname()[1]
        proc = subprocess.Popen([melody, "run", "examples/draft/server.mdy", "--port",
                                 str(port), "--limit", "5"], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        try:
            def request(method, path, text=""):
                conn = HTTPConnection(host, port, timeout=4)
                try:
                    conn.request(method, path, text.encode())
                    response = conn.getresponse()
                    return response.status, response.getheader("Content-Type"), response.read().decode()
                finally:
                    conn.close()

            for _ in range(80):
                try:
                    status, mime, page = request("GET", "/")
                    break
                except ConnectionRefusedError:
                    if proc.poll() is not None:
                        self.fail(proc.stderr.read().decode())
                    time.sleep(.025)
            else:
                self.fail("Local server did not start")
            self.assertEqual(status, 200)
            self.assertIn("text/html", mime)
            self.assertIn("/api/metrics", page)
            text = "One café\n" + "two " * 1200
            status, mime, payload = request("POST", "/api/metrics", text)
            self.assertEqual(status, 200)
            self.assertIn("application/json", mime)
            self.assertEqual(json.loads(payload), {"bytes": len(text.encode()), "words": 1202, "seconds": 361})
            self.assertEqual(request("GET", "/missing")[0], 404)
            self.assertEqual(request("GET", "/api/metrics")[0], 405)
            self.assertEqual(json.loads(request("POST", "/api/metrics")[2])["words"], 0)
            self.assertEqual(proc.wait(timeout=5), 0)
        finally:
            if proc.poll() is None:
                proc.terminate()
            stdout, stderr = proc.communicate(timeout=5)
            if stderr:
                print(stdout, stderr)

    def test_agent(self):
        calls = []

        class Model(BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def do_POST(self):
                request = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
                calls.append((self.path, request))
                action = {"tool": "measure_draft"} if len(calls) == 1 else {"answer": "Three words"}
                body = json.dumps({"response": json.dumps(action)}).encode()
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                chunked = len(calls) == 2
                if chunked:
                    self.send_header("Transfer-Encoding", "chunked")
                else:
                    self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                if chunked:
                    for part in (body[:5], body[5:]):
                        self.wfile.write(f"{len(part):x}\r\n".encode() + part + b"\r\n")
                    self.wfile.write(b"0\r\n\r\n")
                else:
                    self.wfile.write(body)

        with HTTPServer((host, 0), Model) as server:
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            try:
                result = run(melody, "run", "examples/draft/agent.mdy", "--model", "test-local",
                             "--port", str(server.server_port), "--text", "One two three", check=False)
                self.assertEqual(result.returncode, 0, result.stderr)
            finally:
                server.shutdown()
                thread.join()
        self.assertEqual(result.stdout.strip(), "Three words")
        self.assertEqual(len(calls), 2)
        self.assertEqual(calls[0][0], "/api/generate")
        self.assertEqual(calls[0][1]["model"], "test-local")
        self.assertFalse(calls[0][1]["stream"])
        self.assertIn('"words":3', calls[1][1]["prompt"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
