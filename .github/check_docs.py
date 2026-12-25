"""Check tracked project documents using only the Python standard library."""

import posixpath
import re
import subprocess
from pathlib import Path
from urllib.parse import unquote, urlsplit

required = {
    "README.md", "LICENSE", "CONTRIBUTING.md", "ROADMAP.md",
    "CODE_OF_CONDUCT.md", "SECURITY.md", "docs/licensing.md",
}
tracked = set(subprocess.check_output(["git", "ls-files", "-z"]).decode().split("\0"))
tracked.discard("")
errors = []
for name in sorted(required - tracked):
    errors.append(f"Missing document {name}")
for name in sorted(tracked):
    if not name.endswith(".md") and name != "LICENSE":
        continue
    body = Path(name).read_text(encoding="utf-8")
    if not body.strip():
        errors.append(f"Empty document {name}")
    fenced = False
    for number, line in enumerate(body.splitlines(), 1):
        if line.lstrip().startswith(("```", "~~~")):
            fenced = not fenced
            continue
        if fenced:
            continue
        if line.rstrip() != line:
            errors.append(f"{name}:{number} trailing whitespace")
        for href in re.findall(r"\]\(([^\s)]+)", line):
            link = urlsplit(href)
            if link.scheme or link.netloc or not link.path:
                continue
            target = posixpath.join(posixpath.dirname(name), unquote(link.path))
            if posixpath.normpath(target) not in tracked:
                errors.append(f"{name}:{number} missing target {href}")
if errors:
    raise SystemExit("\n".join(errors))
print("Documentation checks passed.")
