"""Export the C/C++ compile actions selected by Bazel to the workspace root."""
import json
import os
from pathlib import Path
import subprocess
import sys


def bazel(*arguments):
    return subprocess.check_output([os.environ.get("BAZEL", "bazel"), *arguments], text=True)


def main():
    root = Path(bazel("info", "workspace").strip())
    os.chdir(root)
    target = sys.argv[1] if len(sys.argv) > 1 else "//..."
    graph = json.loads(bazel("aquery", "--output=jsonproto", "--include_commandline",
                             f'mnemonic("CppCompile", deps({target}))'))
    directory = bazel("info", "execution_root").strip()
    entries = []
    for action in graph.get("actions", []):
        args = action["arguments"]
        for i, arg in enumerate(args[:-1]):
            if arg in ("-c", "/c"):
                entries.append(dict(directory=directory, arguments=args, file=args[i + 1]))
                break
    if not entries:
        raise SystemExit("No C/C++ compile commands found")
    (root / "compile_commands.json").write_text(json.dumps(entries, indent=2) + "\n")


if __name__ == "__main__":
    main()
