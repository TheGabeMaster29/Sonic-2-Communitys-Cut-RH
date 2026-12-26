#!/usr/bin/env python3
"""Copy a checkout into a lowercase tree for the Linux asl build.

asl without -U looks up include paths case-insensitively, matching the
Windows asw build. The copy lowercases every path so a preload library can
fold lookups onto those names. Game files in the checkout stay unchanged.
"""

import os
import shutil
import sys


def copy_lowercase(src, dst):
    if os.path.exists(dst):
        shutil.rmtree(dst)
    os.makedirs(dst)
    for dirpath, dirnames, filenames in os.walk(src):
        dirnames[:] = [name for name in dirnames if name != ".git"]
        rel = os.path.relpath(dirpath, src)
        target_dir = dst if rel == "." else os.path.join(dst, rel.lower())
        os.makedirs(target_dir, exist_ok=True)
        for name in filenames:
            source = os.path.join(dirpath, name)
            target = os.path.join(target_dir, name.lower())
            if os.path.lexists(target):
                raise SystemExit(f"lowercase name collision: {target}")
            shutil.copy2(source, target, follow_symlinks=False)


def main():
    if len(sys.argv) != 3:
        raise SystemExit("usage: prepare-case-insensitive-tree.py SRC DEST")
    copy_lowercase(sys.argv[1], sys.argv[2])


if __name__ == "__main__":
    main()
