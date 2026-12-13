"""Verify two independent relaxed runs in a single world replay process."""
from pathlib import Path
import subprocess
import sys
import tempfile

from paired_replay import read_runs


def check(binary, capture):
    local = Path(__file__).resolve().parents[1] / ".local"
    with tempfile.TemporaryDirectory(dir=local) as tmp:
        trace = Path(tmp) / "imports.txt"
        result = subprocess.run([binary, capture, "2", "--timing", "--relax-trace", trace, "--state-digest"],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if result.returncode:
            sys.exit(result.stdout[-900:])
        _, outcomes = read_runs(result.stdout, 2, relaxed=True, transcript=True)
        if outcomes[0] != outcomes[1]:
            sys.exit(f"Repeated replay differs: {outcomes}")
        lines = trace.read_text().splitlines()
        count = len(lines) // 2
        if not count or lines[:count] != lines[count:]:
            sys.exit("Missing or different import trace on the second run")
        for index, line in enumerate(lines[:count]):
            if line.split()[0] != str(index):
                sys.exit(f"Unexpected import index at {index}")
        if int(lines[-1].split()[-2], 16) != int(outcomes[-1]["import digest"], 16):
            sys.exit("Trace does not reach the reported import digest")
        print(f"Two complete runs with {count} identical imports each")


if __name__ == "__main__":
    check(*sys.argv[1:])
