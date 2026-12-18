"""Run git on a work tree, from Windows or from inside WSL.

Worktrees under worktrees\\ are made by Windows git, which writes an absolute
Windows path into the worktree's .git file: `gitdir: E:/.../.git/worktrees/x`
from Git for Windows, or `gitdir: /e/.../.git/worktrees/x` from an MSYS2 git.
Linux git in the gow-decomp distro cannot read that path, so every git command
the tools run from such a worktree inside WSL would fail. env_for() returns an
environment that points git at the translated path (/mnt/e/...) for that one
command, without changing the .git file Windows git relies on.

It also drops git's location variables (GIT_DIR and the like) inherited from
the caller, such as a git hook, so a command meant for one repository never
reaches another.
"""
import os
import re
import subprocess

# Variables that tell git which repository, work tree or index to use.
GIT_LOCATION_VARS = (
    "GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE", "GIT_COMMON_DIR",
    "GIT_OBJECT_DIRECTORY", "GIT_ALTERNATE_OBJECT_DIRECTORIES",
    "GIT_NAMESPACE", "GIT_PREFIX", "GIT_CEILING_DIRECTORIES",
)
# Where WSL mounts Windows drives (its default automount root).
WSL_MOUNT_ROOT = "/mnt"
GITDIR_PREFIX = "gitdir:"
WINDOWS_PATH = re.compile(r"^([A-Za-z]):[\\/](.*)$")
MSYS_PATH = re.compile(r"^/([A-Za-z])/(.*)$")


def windows_to_wsl(path, mount_root=WSL_MOUNT_ROOT, exists=os.path.exists):
    """E:/Games/x, E:\\Games\\x or MSYS2's /e/Games/x -> /mnt/e/Games/x.

    None if the path is not a Windows drive path. An MSYS2-style path is
    taken as one only when it does not exist as it stands, so a real Linux
    path such as /e/... is left alone.
    """
    m = WINDOWS_PATH.match(path)
    if not m:
        m = MSYS_PATH.match(path)
        if not m or exists(path):
            return None
    rest = m.group(2).replace("\\", "/")
    return f"{mount_root.rstrip('/')}/{m.group(1).lower()}/{rest}"


def env_for(root, base_env=None, mount_root=WSL_MOUNT_ROOT, native=None):
    """The environment for running git with `root` as the work tree."""
    if native is None:
        native = os.name == "nt"
    env = {k: v for k, v in (os.environ if base_env is None else base_env).items()
           if k not in GIT_LOCATION_VARS}
    dotgit = os.path.join(root, ".git")
    if native or not os.path.isfile(dotgit):
        return env
    with open(dotgit, encoding="utf-8") as f:
        line = f.readline().strip()
    if line.startswith(GITDIR_PREFIX):
        translated = windows_to_wsl(line[len(GITDIR_PREFIX):].strip(), mount_root)
        if translated:
            env["GIT_DIR"] = translated
            env["GIT_WORK_TREE"] = os.path.abspath(root)
    return env


def run(args, root, env=None, **kwargs):
    """subprocess.run(["git", *args]) in `root`, with env_for(root)."""
    return subprocess.run(["git", *args], cwd=root, env=env_for(root, env), **kwargs)
