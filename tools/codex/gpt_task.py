#!/usr/bin/env python3
"""Run one GPT subagent (Codex CLI) on a brief, unattended, in a worktree.

Runs inside the gow-decomp WSL distro, under tools/limit.sh, so the subagent
and every check it runs stay on this project's processors and hold the
one-check-at-a-time lock for the whole run:

    wsl -d gow-decomp --cd <worktree> -- env GOW_CPUS=0-3 \\
        GOW_WIN32_RUNNER=/opt/wibo/1.2.0-gow/wibo-x86_64 sh tools/limit.sh \\
        python3 -I tools/codex/gpt_task.py --cd <worktree> --task <brief.md> --out <new folder> [--read-only]

The run uses the person's ChatGPT sign-in, never an API key: API-key variables
are removed from the environment, and the run is refused unless
`codex login status` reports ChatGPT. Codex runs with the project's own home
(GOW_CODEX_HOME, default ~/.codex-gow), whose config.toml this script writes
before every run from tools/codex/profile.toml plus the machine's deny list
(deny.txt in that home: one absolute path per line, the folders a run may
never read, such as the disc image, the SDK and other projects; it stays on
the PC because it names the person's paths). The run is refused without it.

The sandbox is Codex's permissions profile, never --sandbox (which would make
Codex ignore the profile): `gow-subagent` writes only the worktree and the
run's work folder, `gow-reader` (--read-only) writes nothing; neither has the
network or the shared /tmp. TMPDIR points into the run folder, and git into the worktree (tools/gitenv.py),
so git works for the subagent in a worktree made by Windows git.

The out folder must not exist yet. It receives prompt.md, events.jsonl,
stderr.log, last.md (the subagent's report) and work/ (scratch the subagent
may write to, with tmp/ inside). Only a short summary is printed.
"""
import argparse
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import gitenv  # noqa: E402
DEFAULT_PROFILE = os.path.join(HERE, "profile.toml")
PREAMBLE = os.path.join(HERE, "preamble.md")
CODEX_HOME_VAR = "GOW_CODEX_HOME"
DEFAULT_CODEX_HOME = os.path.join(os.path.expanduser("~"), ".codex-gow")
CODEX_VAR = "GOW_CODEX"
DEFAULT_CODEX = "/opt/codex/current/codex"
# Codex runs every tool call through this helper, which it looks for beside
# its own executable. Without it each call fails, yet `codex exec` still exits
# 0 (openai/codex#64358), so a run is refused before it starts.
CODE_MODE_HOST = "codex-code-mode-host"
DENY_FILE = "deny.txt"
WRITER, READER = "gow-subagent", "gow-reader"
# The run itself may use four processors, but the byte match inside it only
# two: the subagent's own limit.sh calls start from limit.sh's defaults, so a
# `make` gets two unless the subagent asks for more for other work.
LIMIT_VARS = ("GOW_CPUS", "GOW_JOBS")
API_KEY_VARS = ("OPENAI_API_KEY", "CODEX_API_KEY", "CODEX_ACCESS_TOKEN",
                "AZURE_OPENAI_API_KEY", "OPENAI_BASE_URL")
CHATGPT_MARK = "chatgpt"


class Refused(Exception):
    """The run must not start; the message says why."""


def clean_env(env, codex_home, tmp, worktree=None):
    """The run's environment: no API keys, the project's Codex home, the run's
    temp folder, and git pointed at the worktree (gitenv), so git works for
    the subagent in a worktree Windows git made."""
    if worktree is not None:
        env = gitenv.env_for(worktree, env)
    out = {k: v for k, v in env.items()
           if k.upper() not in API_KEY_VARS and k not in LIMIT_VARS}
    out["CODEX_HOME"] = codex_home
    out["TMPDIR"] = out["TMP"] = out["TEMP"] = tmp
    return out


def signed_in_with_chatgpt(status_output, returncode):
    text = status_output.lower()
    return returncode == 0 and CHATGPT_MARK in text and "api key" not in text


def build_prompt(preamble, brief):
    return preamble.rstrip("\n") + "\n\n" + brief.strip("\n") + "\n"


def toml_string(s):
    """A TOML basic string holding s."""
    return json.dumps(s, ensure_ascii=False)


def read_deny(path):
    """The absolute paths listed in the machine's deny file, one per line."""
    if not os.path.isfile(path):
        raise Refused(f"{path} is missing: list the folders a run may never read "
                      "(docs/subagents.md)")
    paths = []
    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if not os.path.isabs(line):
                raise Refused(f"{path}:{n}: {line!r} is not an absolute path")
            paths.append(os.path.normpath(line))
    if not paths:
        raise Refused(f"{path} lists no folders")
    return paths


def build_config(profile, deny, worktree, work, read_only=False):
    """config.toml for one run: which permissions profile the run uses, the
    profile file, then each permissions profile's filesystem rules for this
    machine and this run."""
    for path in deny:
        if path == worktree or worktree.startswith(path + os.sep):
            raise Refused(f"the worktree {worktree} lies in denied {path}")
    chosen = READER if read_only else WRITER
    # A top-level key, so it goes before the profile's first table.
    lines = [f"default_permissions = {toml_string(chosen)}", "", profile.rstrip("\n"), ""]
    for name, writable in ((WRITER, [work]), (READER, [])):
        lines.append(f"[permissions.{name}.filesystem]")
        lines.append('":slash_tmp" = "deny"')
        for path in writable:
            lines.append(f'{toml_string(path)} = "write"')
        for path in deny:
            lines.append(f'{toml_string(path)} = "deny"')
        lines.append("")
    return "\n".join(lines)


def check_worktree(worktree):
    """A linked git worktree, never the main checkout, which stays on main."""
    def git(*args):
        r = gitenv.run(list(args), worktree, capture_output=True, text=True)
        if r.returncode:
            raise Refused(f"{worktree} is not a git worktree: {r.stderr.strip()}")
        return os.path.normpath(os.path.join(worktree, r.stdout.strip()))
    if git("rev-parse", "--git-dir") == git("rev-parse", "--git-common-dir"):
        raise Refused(f"{worktree} is the main checkout; give the thread's own worktree")


def check_code_mode_host(codex):
    """The helper Codex needs for tool calls sits beside the real executable."""
    host = os.path.join(os.path.dirname(os.path.realpath(codex)), CODE_MODE_HOST)
    if not (os.path.isfile(host) and os.access(host, os.X_OK)):
        raise Refused(f"no {CODE_MODE_HOST} beside {os.path.realpath(codex)}: install the "
                      "one from the same Codex release (docs/subagents.md)")


def codex_args(codex, worktree, out):
    # The permissions profile is chosen in config.toml (build_config).
    return [codex, "exec", "--strict-config", "--cd", worktree, "--skip-git-repo-check",
            "--json", "--output-last-message", os.path.join(out, "last.md"),
            "-"]  # the prompt comes on stdin


def summarise(events_path):
    """From events.jsonl: (summary line, errors). Errors are Codex's own
    error items and failed turns, which `codex exec` can report while still
    exiting 0; a command that exits nonzero is the subagent's business and
    only counted."""
    usage = {"input_tokens": 0, "cached_input_tokens": 0, "output_tokens": 0}
    commands = failed = errors = 0
    with open(events_path, encoding="utf-8", errors="replace") as f:
        for line in f:
            try:
                event = json.loads(line)
            except json.JSONDecodeError:
                continue
            kind = event.get("type")
            if kind == "turn.completed":
                for key in usage:
                    usage[key] += event.get("usage", {}).get(key, 0)
            elif kind in ("turn.failed", "error"):
                errors += 1
            elif kind == "item.completed":
                item = event.get("item", {})
                if item.get("type") == "error":
                    errors += 1
                # Codex's code mode reports tool calls; older builds, commands.
                elif item.get("type") in ("tool_call", "command_execution"):
                    commands += 1
                    if item.get("status") == "failed" or item.get("exit_code") not in (0, None):
                        failed += 1
    line = (f"{commands} tool calls ({failed} failed or nonzero), {errors} Codex errors, tokens: "
            + ", ".join(f"{k} {v}" for k, v in usage.items()))
    return line, errors


def prepare(args):
    """Check everything and write the run's files; return (command, env, prompt)."""
    worktree = os.path.realpath(args.cd)
    out = os.path.realpath(args.out)
    if not os.path.isdir(worktree):
        raise Refused(f"no worktree at {worktree}")
    check_worktree(worktree)
    if os.path.exists(out):
        raise Refused(f"{out} exists; give every run a new folder")
    if out == worktree or out.startswith(worktree + os.sep):
        raise Refused("the run folder must be outside the worktree")
    if not os.environ.get("GOW_LOCK_HELD"):
        raise Refused("run this under tools/limit.sh, which holds the check lock for the run")
    check_code_mode_host(args.codex)
    codex_home = os.path.realpath(os.environ.get(CODEX_HOME_VAR, DEFAULT_CODEX_HOME))
    # The Codex home holds the sign-in: a run never reads it.
    deny = read_deny(os.path.join(codex_home, DENY_FILE)) + [codex_home]
    with open(args.profile, encoding="utf-8") as f:
        profile = f.read()
    work = os.path.join(out, "work")
    config = build_config(profile, deny, worktree, work, args.read_only)

    os.makedirs(os.path.join(work, "tmp"))
    with open(os.path.join(codex_home, "config.toml"), "w", encoding="utf-8") as f:
        f.write(config)
    env = clean_env(os.environ, codex_home, os.path.join(work, "tmp"), worktree)
    status = subprocess.run([args.codex, "login", "status"], env=env,
                            capture_output=True, text=True, errors="replace")
    if not signed_in_with_chatgpt(status.stdout + status.stderr, status.returncode):
        raise Refused(f"Codex in {codex_home} is not signed in with ChatGPT "
                      f"(run `CODEX_HOME={codex_home} {args.codex} login --device-auth`)")
    with open(PREAMBLE, encoding="utf-8") as f:
        preamble = f.read()
    with open(args.task, encoding="utf-8") as f:
        prompt = build_prompt(preamble, f.read())
    with open(os.path.join(out, "prompt.md"), "w", encoding="utf-8") as f:
        f.write(prompt)
    return codex_args(args.codex, worktree, out), env, prompt, out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--cd", required=True, help="the thread's worktree")
    ap.add_argument("--task", required=True, help="the brief, a Markdown file")
    ap.add_argument("--out", required=True, help="run folder to create")
    ap.add_argument("--read-only", action="store_true", help="for surveys and reviews")
    ap.add_argument("--profile", default=DEFAULT_PROFILE)
    ap.add_argument("--codex", default=os.environ.get(CODEX_VAR, DEFAULT_CODEX))
    args = ap.parse_args(argv)
    try:
        command, env, prompt, out = prepare(args)
    except Refused as e:
        print(f"gpt_task: refused: {e}", file=sys.stderr)
        return 2

    events = os.path.join(out, "events.jsonl")
    with open(events, "wb") as ev, open(os.path.join(out, "stderr.log"), "wb") as err:
        r = subprocess.run(command, input=prompt.encode("utf-8"), stdout=ev, stderr=err, env=env)
    state = "report in last.md" if os.path.exists(os.path.join(out, "last.md")) else "no report"
    summary, errors = summarise(events)
    print(f"gpt_task: exit {r.returncode}, {state}, {summary}, run folder {out}")
    if r.returncode == 0 and errors:
        print("gpt_task: failed: Codex reported errors (events.jsonl, stderr.log)", file=sys.stderr)
        return 1
    return r.returncode


if __name__ == "__main__":
    sys.exit(main())
