#!/usr/bin/env python3
"""Run one GPT subagent (Codex CLI) on a brief, unattended, in a worktree.

    py -3.12 -I tools\\codex\\gpt_task.py --cd <worktree> --task <brief.md> --out <new folder>
        [--add-dir <dir>]... [--read-only] [--codex <path to codex.exe>]

The run uses the person's ChatGPT sign-in, never an API key: API-key variables
are removed from the environment, and the run is refused unless
`codex login status` reports ChatGPT. The profile (tools/codex/profile.toml
unless --profile is given) is copied into the project's own Codex home
(GOW_CODEX_HOME, default ~/.codex-gow) as config.toml. The prompt is the fixed
preamble (tools/codex/preamble.md) followed by the brief.

The out folder must not exist yet. It receives prompt.md, events.jsonl,
stderr.log, last.md (the subagent's report) and work/ (scratch the subagent
may write to). Only a one-line summary is printed.
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_PROFILE = os.path.join(HERE, "profile.toml")
PREAMBLE = os.path.join(HERE, "preamble.md")
CODEX_HOME_VAR = "GOW_CODEX_HOME"
DEFAULT_CODEX_HOME = os.path.join(os.path.expanduser("~"), ".codex-gow")
API_KEY_VARS = ("OPENAI_API_KEY", "CODEX_API_KEY", "AZURE_OPENAI_API_KEY", "OPENAI_BASE_URL")
CHATGPT_MARK = "chatgpt"


def clean_env(env, codex_home):
    out = {k: v for k, v in env.items() if k.upper() not in API_KEY_VARS}
    out["CODEX_HOME"] = codex_home
    return out


def signed_in_with_chatgpt(status_output, returncode):
    text = status_output.lower()
    return returncode == 0 and CHATGPT_MARK in text and "api key" not in text


def build_prompt(preamble, brief):
    return preamble.rstrip("\n") + "\n\n" + brief.strip("\n") + "\n"


def codex_args(codex, worktree, out, add_dirs, read_only):
    args = [codex, "exec", "--cd", worktree, "--skip-git-repo-check", "--json",
            "--output-last-message", os.path.join(out, "last.md"),
            "--sandbox", "read-only" if read_only else "workspace-write"]
    if not read_only:
        for d in [os.path.join(out, "work"), *add_dirs]:
            args += ["--add-dir", d]
    args.append("-")  # the prompt comes on stdin
    return args


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--cd", required=True, help="the thread's worktree")
    ap.add_argument("--task", required=True, help="the brief, a Markdown file")
    ap.add_argument("--out", required=True, help="run folder to create")
    ap.add_argument("--add-dir", action="append", default=[], help="extra writable folder")
    ap.add_argument("--read-only", action="store_true", help="for surveys and reviews")
    ap.add_argument("--profile", default=DEFAULT_PROFILE)
    ap.add_argument("--codex", default=os.environ.get("GOW_CODEX", "codex"))
    args = ap.parse_args(argv)

    worktree = os.path.abspath(args.cd)
    out = os.path.abspath(args.out)
    if not os.path.isdir(worktree):
        sys.exit(f"no worktree at {worktree}")
    if os.path.exists(out):
        sys.exit(f"{out} exists; give every run a new folder")
    codex_home = os.environ.get(CODEX_HOME_VAR, DEFAULT_CODEX_HOME)
    os.makedirs(codex_home, exist_ok=True)
    shutil.copyfile(args.profile, os.path.join(codex_home, "config.toml"))
    env = clean_env(os.environ, codex_home)

    status = subprocess.run([args.codex, "login", "status"], env=env,
                            capture_output=True, text=True, errors="replace")
    if not signed_in_with_chatgpt(status.stdout + status.stderr, status.returncode):
        sys.exit(f"refusing to run: Codex in {codex_home} is not signed in with ChatGPT "
                 f"(run `codex login` with CODEX_HOME={codex_home})")

    os.makedirs(os.path.join(out, "work"))
    with open(PREAMBLE, encoding="utf-8") as f:
        preamble = f.read()
    with open(args.task, encoding="utf-8") as f:
        prompt = build_prompt(preamble, f.read())
    with open(os.path.join(out, "prompt.md"), "w", encoding="utf-8") as f:
        f.write(prompt)

    with open(os.path.join(out, "events.jsonl"), "wb") as events, \
            open(os.path.join(out, "stderr.log"), "wb") as err:
        r = subprocess.run(codex_args(args.codex, worktree, out, args.add_dir, args.read_only),
                           input=prompt.encode("utf-8"), stdout=events, stderr=err, env=env)
    report = os.path.join(out, "last.md")
    state = "report in last.md" if os.path.exists(report) else "no report"
    print(f"gpt_task: exit {r.returncode}, {state}, run folder {out}")
    return r.returncode


if __name__ == "__main__":
    sys.exit(main())
