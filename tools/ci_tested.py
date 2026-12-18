#!/usr/bin/env python3
"""Tell CI whether a push to main repeats a run that already passed.

    python tools/ci_tested.py    # in GitHub Actions, on a push to main

A push to main is usually a squash merge of a PR whose branch CI has just
tested. When the merged PR's head commit has the same tree as the pushed
commit, and this workflow's push run on that head commit succeeded, every job
that checks only the tree would repeat that run. This writes `skip=true` to
$GITHUB_OUTPUT in that case and `skip=false` otherwise, with the reason.

Only a push run on the PR's head counts: it checked out exactly that tree. A
pull_request run tested GitHub's merge of the PR into the main of that moment,
whose tree the API does not give. The skip relies on main never being
force-pushed (docs/ci.md).

If the GitHub API cannot be reached or answers with an error, the answer is
`skip=false` with a warning: every job then runs in full.
"""
import json
import os
import sys
import urllib.parse
import urllib.request

API_VERSION = "2022-11-28"
RUNS_PER_PAGE = 100


def tree_of(api, repo, sha):
    return api(f"/repos/{repo}/git/commits/{sha}")["tree"]["sha"]


def decide(api, repo, sha, workflow):
    """Return (skip, reason) for a push of `sha` to the default branch.

    `api(path)` returns the decoded JSON of a GET on the GitHub REST API.
    `workflow` is the workflow file's name, such as ci.yml.
    """
    tree = tree_of(api, repo, sha)
    pulls = [pr for pr in api(f"/repos/{repo}/commits/{sha}/pulls")
             if pr.get("merged_at") and pr.get("merge_commit_sha") == sha]
    if not pulls:
        return False, f"{sha[:10]} is not the merge commit of a merged PR"
    for pr in pulls:
        head = pr["head"]["sha"]
        if tree_of(api, repo, head) != tree:
            continue
        query = urllib.parse.urlencode({
            "head_sha": head, "event": "push", "status": "success",
            "per_page": RUNS_PER_PAGE,
        })
        runs = api(f"/repos/{repo}/actions/workflows/{workflow}/runs?{query}")
        for run in runs.get("workflow_runs", []):
            if run.get("conclusion") == "success" and run.get("head_sha") == head:
                return True, (f"PR #{pr['number']}: {workflow} passed on its head "
                              f"{head[:10]} (run {run['id']}), same tree as {sha[:10]}")
        return False, f"PR #{pr['number']}: no successful push run of {workflow} on {head[:10]}"
    return False, f"no merged PR's head has the tree of {sha[:10]}"


def github_api(base, token):
    def api(path):
        req = urllib.request.Request(base + path, headers={
            "Accept": "application/vnd.github+json",
            "Authorization": f"Bearer {token}",
            "X-GitHub-Api-Version": API_VERSION,
        })
        with urllib.request.urlopen(req) as r:
            return json.load(r)
    return api


def workflow_file(workflow_ref):
    """`owner/repo/.github/workflows/ci.yml@refs/heads/main` -> `ci.yml`."""
    return workflow_ref.split("@", 1)[0].rsplit("/", 1)[-1]


def main(env=os.environ, api=None):
    repo = env["GITHUB_REPOSITORY"]
    sha = env["GITHUB_SHA"]
    workflow = workflow_file(env["GITHUB_WORKFLOW_REF"])
    api = api or github_api(env.get("GITHUB_API_URL", "https://api.github.com"),
                            env["GITHUB_TOKEN"])
    try:
        skip, reason = decide(api, repo, sha, workflow)
    except OSError as e:  # urllib's URLError and HTTPError included
        skip, reason = False, f"GitHub API error, running every job: {e}"
        print(f"::warning::ci_tested: {reason}")
    print(f"ci_tested: skip={'true' if skip else 'false'}: {reason}")
    with open(env["GITHUB_OUTPUT"], "a", encoding="utf-8") as f:
        f.write(f"skip={'true' if skip else 'false'}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
