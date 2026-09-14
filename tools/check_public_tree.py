#!/usr/bin/env python3
"""Check tracked paths for private deployment files and obvious credentials."""

import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    paths = (
        subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT)
        .decode()
        .split("\0")
    )
    errors = []
    forbidden = re.compile(
        r"(^|/)(runtime|backups|build[^/]*|generated|\.venv|\.impeccable)/|(^|/)(paperplane\.local\.json|\.env(?:\..*)?|memo\.wav|sdkconfig)$"
    )
    secret = re.compile(
        rb"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----|(?:ghp|github_pat)_[A-Za-z0-9_]{30,}"
    )
    for name in filter(None, paths):
        if forbidden.search(name):
            errors.append(f"Private/generated path: {name}")
        data = (ROOT / name).read_bytes()
        if secret.search(data):
            errors.append(f"Possible credential: {name}")
    if errors:
        raise SystemExit("\n".join(errors))
    print("Public tree checks passed (tracked paths and obvious credentials).")


if __name__ == "__main__":
    main()
