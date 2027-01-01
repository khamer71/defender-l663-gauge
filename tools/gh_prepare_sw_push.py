#!/usr/bin/env python3
"""
Offline helper for software-only GitHub Git Data REST API pushes.

Why offline? Antigravity's GitHub plugin injects OAuth proxy auth only when
gh.cmd is invoked directly from the top-level shell command (not as a child
subprocess of Python). This helper performs all local file validation,
software-only boundary enforcement (blocking cad/ and hardware docs/),
base64 encoding, and JSON request body generation so every gh.cmd call stays
a simple, single-line, prefix-matchable command.

Subcommands:
  blobs   Validate software files and write blob_0.json..blob_N.json + manifest.json
  commit  Write tree.json, commit.json, and patch.json from uploaded blob SHAs
"""

from __future__ import annotations

import argparse
import base64
import json
import subprocess
import sys
from pathlib import Path
from typing import Dict, List

NOREPLY_SUFFIX = "@users.noreply.github.com"

REPO_ROOT = Path(__file__).resolve().parents[1]
ALLOWED_PREFIXES = (
    "ui/",
    "sim/",
    "firmware/",
    "android/",
    "spec/",
    "tools/",
    "tests/",
    ".github/",
    ".githooks/",
)
ALLOWED_EXACT = {"CMakeLists.txt", ".gitignore", "README.md", ".editorconfig", "justfile", "biome.json", ".clang-format", ".clang-tidy"}


def validate_sw_path(raw: str) -> str:
    norm = raw.strip().replace("\\", "/").lstrip("/")
    if not norm:
        raise ValueError("Empty path.")
    low = norm.lower()
    if low.startswith("cad/") or low.startswith("docs/"):
        raise ValueError(f"BLOCKED by software-only guardrail: '{norm}' belongs to the hardware thread.")
    if norm not in ALLOWED_EXACT and not any(low.startswith(p) for p in ALLOWED_PREFIXES):
        raise ValueError(f"BLOCKED: '{norm}' is outside allowed software paths.")
    full = REPO_ROOT / Path(norm)
    if not full.is_file():
        raise FileNotFoundError(f"File not found: {full}")
    return norm


def cmd_blobs(out_dir: Path, files: List[str]) -> int:
    out_dir.mkdir(parents=True, exist_ok=True)
    manifest = []
    for idx, raw in enumerate(files):
        rel = validate_sw_path(raw)
        data = (REPO_ROOT / Path(rel)).read_bytes()
        b64 = base64.b64encode(data).decode("ascii")
        blob_path = out_dir / f"blob_{idx}.json"
        blob_path.write_text(
            json.dumps({"content": b64, "encoding": "base64"}, separators=(",", ":")),
            encoding="utf-8",
        )
        manifest.append({"index": idx, "path": rel, "blob_file": str(blob_path), "bytes": len(data)})
        print(f"Prepared blob_{idx}.json -> {rel} ({len(data)} bytes)")
    (out_dir / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    return 0


def _read_git_config(key: str) -> str:
    res = subprocess.run(
        ["git", "config", "--get", key],
        cwd=REPO_ROOT,
        capture_output=True,
        text=True,
        check=False,
    )
    if res.returncode != 0:
        return ""
    return res.stdout.strip()


def resolve_git_identity(
    author_name: str = "",
    author_email: str = "",
    allow_personal_email: bool = False,
) -> Dict[str, str]:
    name = author_name.strip() or _read_git_config("user.name")
    email = author_email.strip() or _read_git_config("user.email")
    if not name:
        raise ValueError(
            "Missing git user.name. Set `git config user.name \"...\"` or pass --author-name."
        )
    if not email:
        raise ValueError(
            "Missing git user.email. Set `git config user.email \"...\"` or pass --author-email."
        )
    if not allow_personal_email and not email.lower().endswith(NOREPLY_SUFFIX):
        raise ValueError(
            f"BLOCKED: git user.email '{email}' is not a GitHub noreply address (*{NOREPLY_SUFFIX}). "
            "Configure git user.email to your GitHub noreply address, or pass --allow-personal-email to override."
        )
    return {"name": name, "email": email}


def cmd_commit(
    out_dir: Path,
    base_tree: str,
    parent: str,
    message: str,
    blobs: List[str],
    author_name: str = "",
    author_email: str = "",
    allow_personal_email: bool = False,
) -> int:
    identity = resolve_git_identity(
        author_name=author_name,
        author_email=author_email,
        allow_personal_email=allow_personal_email,
    )
    out_dir.mkdir(parents=True, exist_ok=True)
    tree_items = []
    for spec in blobs:
        if "=" not in spec:
            raise ValueError(f"Expected path=sha, got: {spec}")
        path_raw, sha = spec.split("=", 1)
        rel = validate_sw_path(path_raw)
        sha = sha.strip()
        if len(sha) != 40:
            raise ValueError(f"Invalid 40-char git blob SHA for '{rel}': {sha}")
        mode = "100755" if rel.startswith(".githooks/") else "100644"
        tree_items.append({"path": rel, "mode": mode, "type": "blob", "sha": sha})

    (out_dir / "tree.json").write_text(
        json.dumps({"base_tree": base_tree, "tree": tree_items}, separators=(",", ":")),
        encoding="utf-8",
    )
    (out_dir / "commit_template.json").write_text(
        json.dumps(
            {
                "message": message,
                "parents": [parent],
                "author": identity,
                "committer": identity,
            },
            separators=(",", ":"),
        ),
        encoding="utf-8",
    )
    print(
        f"Prepared tree.json ({len(tree_items)} files) and commit_template.json "
        f"({identity['name']} <{identity['email']}>) in {out_dir}"
    )
    return 0


def cmd_finalize(out_dir: Path, tree_sha: str, commit_sha: str | None) -> int:
    if commit_sha:
        (out_dir / "patch.json").write_text(
            json.dumps({"sha": commit_sha, "force": False}, separators=(",", ":")),
            encoding="utf-8",
        )
        print(f"Prepared patch.json -> {commit_sha}")
    else:
        tmpl = json.loads((out_dir / "commit_template.json").read_text(encoding="utf-8"))
        tmpl["tree"] = tree_sha
        (out_dir / "commit.json").write_text(json.dumps(tmpl, separators=(",", ":")), encoding="utf-8")
        print(f"Prepared commit.json -> tree {tree_sha}")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Offline software-only GitHub Git Data payload builder.")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_b = sub.add_parser("blobs", help="Validate software files and emit blob_*.json")
    p_b.add_argument("--out", required=True, help="Output directory for JSON payloads")
    p_b.add_argument("files", nargs="+", help="Relative software file paths")

    p_c = sub.add_parser("commit", help="Emit tree.json and commit_template.json")
    p_c.add_argument("--out", required=True)
    p_c.add_argument("--base-tree", required=True)
    p_c.add_argument("--parent", required=True)
    p_c.add_argument("-m", "--message", required=True)
    p_c.add_argument("--blob", action="append", required=True, help="path=sha pair (repeatable)")
    p_c.add_argument("--author-name", default="", help="Override git config user.name")
    p_c.add_argument("--author-email", default="", help="Override git config user.email")
    p_c.add_argument(
        "--allow-personal-email",
        action="store_true",
        help="Allow non-@users.noreply.github.com email addresses",
    )

    p_f = sub.add_parser("finalize", help="Emit commit.json (from --tree) or patch.json (from --commit)")
    p_f.add_argument("--out", required=True)
    p_f.add_argument("--tree", default="")
    p_f.add_argument("--commit", default="")

    ns = ap.parse_args()
    out_dir = Path(ns.out)
    if ns.cmd == "blobs":
        return cmd_blobs(out_dir, ns.files)
    if ns.cmd == "commit":
        return cmd_commit(
            out_dir,
            ns.base_tree,
            ns.parent,
            ns.message,
            ns.blob,
            author_name=ns.author_name,
            author_email=ns.author_email,
            allow_personal_email=ns.allow_personal_email,
        )
    if ns.cmd == "finalize":
        return cmd_finalize(out_dir, ns.tree, ns.commit or None)
    return 1


if __name__ == "__main__":
    sys.exit(main())
