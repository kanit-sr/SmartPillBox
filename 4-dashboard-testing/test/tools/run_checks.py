"""Run offline checks and save reproducible evidence. Requires Python and Node.js."""
from datetime import datetime, timedelta, timezone
import hashlib
import json
import os
from pathlib import Path
import platform
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[3]
PART = ROOT / "4-dashboard-testing"


def capture(command):
    try:
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True,
                                encoding="utf-8", errors="replace", timeout=120,
                                env={**os.environ, "PYTHONIOENCODING": "utf-8"})
        return result.returncode, result.stdout + result.stderr
    except (OSError, subprocess.TimeoutExpired) as error:
        return 1, str(error)


def main():
    started = datetime.now(timezone(timedelta(hours=7)))
    destination = PART / "test/evidence" / (started.strftime("%Y-%m-%dT%H%M%S-%f") + "-offline")
    destination.mkdir(parents=True, exist_ok=False)
    checks = [
        ("fixture", [sys.executable, "-B", str(PART / "test/tools/validate_payloads.py"), "--mock", str(PART / "dashboard/mock-data.json")]),
        ("checker", [sys.executable, "-B", "-m", "unittest", "discover", "-s", str(PART / "test/automated"), "-p", "test_*.py", "-v"]),
        ("dashboard", ["node", "--test", str(PART / "dashboard/web/tests/core.test.cjs"), str(PART / "dashboard/web/tests/app.test.cjs")]),
        ("bridge", [sys.executable, "-B", "-m", "unittest", "discover", "-s", str(PART / "dashboard/web/tests"), "-p", "test_*.py", "-v"]),
        ("mock-preview", [sys.executable, "-B", str(PART / "tools/mock_box.py"), "--preview"]),
    ]
    results = []
    for name, command in checks:
        code, output = capture(command)
        (destination / f"{name}.txt").write_text(output, encoding="utf-8")
        results.append(dict(name=name, command=command, exit_code=code))
        print(f"{name}: {'PASS' if code == 0 else 'FAIL'}")
    sources = sorted(p for p in PART.rglob("*") if p.suffix in {".py", ".js", ".cjs", ".html", ".css", ".json"}
                     and "evidence" not in p.parts and "__pycache__" not in p.parts)
    manifest = {
        "started_at": started.isoformat(), "python": sys.version, "platform": platform.platform(),
        "node": capture(["node", "--version"])[1].strip(),
        "revision": capture(["git", "rev-parse", "HEAD"])[1].strip(),
        "working_tree": capture(["git", "status", "--short"])[1],
        "sha256": {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sources},
        "checks": results,
    }
    (destination / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    lines = ["# Offline test run", "", f"Started {started.isoformat()}", "",
             f"Base Git revision `{manifest['revision']}` with working-tree edits recorded in manifest.json.", "",
             "Python/Node versions, commands and source hashes are in [manifest.json](manifest.json).", "",
             "| Check | Result | Output |", "|---|---|---|"]
    for result in results:
        name = result["name"]
        lines.append(f"| {name} | {'PASS' if result['exit_code'] == 0 else 'FAIL'} | [{name}.txt]({name}.txt) |")
    lines += ["", "REST calls use mocked NETPIE. UI tests use a simulated DOM.", "",
              "Firmware build, physical hardware, live NETPIE/LINE, browser visual checks and field measurements are NOT RUN by this command."]
    (destination / "run.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(destination / "run.md")
    return int(any(result["exit_code"] != 0 for result in results))


if __name__ == "__main__":
    sys.exit(main())
