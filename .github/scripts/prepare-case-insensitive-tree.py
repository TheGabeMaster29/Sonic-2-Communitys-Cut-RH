#!/usr/bin/env python3
"""Copy a checkout into a lowercase tree and mount it with ciopfs.

asl without -U looks up include paths case-insensitively, matching the
Windows asw build. Linux checkouts are case-sensitive, so CI builds through
this mount instead of renaming game files.
"""

import os
import shutil
import subprocess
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


def mount(real, mountpoint):
    os.makedirs(mountpoint, exist_ok=True)
    attempts = [
        ["ciopfs", real, mountpoint],
        ["sudo", "ciopfs", "-o", "allow_other", real, mountpoint],
    ]
    last_error = None
    for command in attempts:
        result = subprocess.run(command, check=False)
        if result.returncode == 0:
            return
        last_error = result.returncode
    raise SystemExit(f"ciopfs mount failed with status {last_error}")


def main():
    if len(sys.argv) != 4:
        raise SystemExit(
            "usage: prepare-case-insensitive-tree.py SRC REAL_DIR MOUNTPOINT"
        )
    src, real, mountpoint = sys.argv[1:]
    copy_lowercase(src, real)
    mount(real, mountpoint)


if __name__ == "__main__":
    main()
