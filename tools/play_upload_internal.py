#!/usr/bin/env python3
"""
Upload a signed Android App Bundle (.aab) to Google Play Console Internal Testing.

Uses the official Google Play Android Developer API v3 directly (via google-auth
and requests) with three CI-friendly safeguards:
  1. Idempotent versionCode check: skips cleanly (exit 0) if the AAB's versionCode
     was already uploaded to Google Play, so non-release commits never break CI.
  2. Automatic draft-app fallback: attempts status="completed" for instant rollout
     to Internal testers, falling back to status="draft" if Play Console still
     treats the app as a draft app.
  3. Automatic cleanup of abandoned edits on error or skip.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
from pathlib import Path
from typing import Any

PLAY_SCOPE = "https://www.googleapis.com/auth/androidpublisher"
API_ROOT = "https://androidpublisher.googleapis.com/androidpublisher/v3"
UPLOAD_ROOT = "https://androidpublisher.googleapis.com/upload/androidpublisher/v3"


def _write_gh_output(status: str, detail: str = "") -> None:
    out_path = os.environ.get("GITHUB_OUTPUT")
    if not out_path:
        return
    with open(out_path, "a", encoding="utf-8") as fh:
        fh.write(f"play_status={status}\n")
        if detail:
            fh.write(f"play_detail={detail}\n")


def _extract_error_message(resp: Any) -> str:
    try:
        body = resp.json()
        err = body.get("error", {})
        if isinstance(err, dict):
            return str(err.get("message") or body)
        return str(body)
    except Exception:
        return (resp.text or "")[:400]


def upload_to_internal(
    package_name: str,
    aab_path: Path,
    version_code: int,
    version_name: str,
    sa_json_str: str,
    track: str = "internal",
    release_notes: str = "",
) -> tuple[str, str]:
    import requests
    from google.auth.transport.requests import Request
    from google.oauth2 import service_account

    if not aab_path.is_file():
        raise FileNotFoundError(f"AAB not found: {aab_path}")

    info = json.loads(sa_json_str)
    creds = service_account.Credentials.from_service_account_info(info, scopes=[PLAY_SCOPE])
    creds.refresh(Request())
    headers = {"Authorization": f"Bearer {creds.token}"}

    app_base = f"{API_ROOT}/applications/{package_name}"
    upload_base = f"{UPLOAD_ROOT}/applications/{package_name}"

    # 1. Create edit
    resp = requests.post(f"{app_base}/edits", headers=headers, json={}, timeout=30)
    if not resp.ok:
        raise RuntimeError(f"Create edit failed (HTTP {resp.status_code}): {_extract_error_message(resp)}")
    edit_id = resp.json()["id"]
    print(f"[PLAY] Created edit {edit_id} for {package_name}")

    def _delete_edit() -> None:
        try:
            requests.delete(f"{app_base}/edits/{edit_id}", headers=headers, timeout=15)
        except Exception:
            pass

    try:
        # 2. Check existing bundles so duplicate versionCode skips cleanly
        b_resp = requests.get(f"{app_base}/edits/{edit_id}/bundles", headers=headers, timeout=30)
        if b_resp.ok:
            existing_codes = {int(b["versionCode"]) for b in b_resp.json().get("bundles", []) if "versionCode" in b}
            if version_code in existing_codes:
                _delete_edit()
                msg = f"versionCode {version_code} (v{version_name}) already uploaded to Google Play"
                print(f"[PLAY] SKIP: {msg}")
                return "skipped_existing", msg

        # 3. Upload signed AAB
        aab_bytes = aab_path.read_bytes()
        print(f"[PLAY] Uploading {aab_path.name} ({len(aab_bytes)} bytes)...")
        up_headers = {**headers, "Content-Type": "application/octet-stream"}
        up_resp = requests.post(
            f"{upload_base}/edits/{edit_id}/bundles",
            params={"uploadType": "media"},
            headers=up_headers,
            data=aab_bytes,
            timeout=180,
        )
        if not up_resp.ok:
            err_msg = _extract_error_message(up_resp)
            if "already been used" in err_msg.lower():
                _delete_edit()
                msg = f"versionCode {version_code} (v{version_name}) already exists on Google Play"
                print(f"[PLAY] SKIP: {msg}")
                return "skipped_existing", msg
            raise RuntimeError(f"Upload AAB failed (HTTP {up_resp.status_code}): {err_msg}")
        uploaded_vc = int(up_resp.json().get("versionCode", version_code))
        print(f"[PLAY] Uploaded bundle versionCode={uploaded_vc}")

        # 4. Assign to Internal testing track (completed -> fallback to draft if app is in draft state)
        notes_text = release_notes or f"Automated CI build v{version_name} (versionCode {uploaded_vc})."
        chosen_status = "completed"
        for status_candidate in ("completed", "draft"):
            release_body: dict[str, Any] = {
                "track": track,
                "releases": [
                    {
                        "name": f"{version_name} ({uploaded_vc})",
                        "versionCodes": [str(uploaded_vc)],
                        "status": status_candidate,
                        "releaseNotes": [{"language": "en-US", "text": notes_text[:500]}],
                    }
                ],
            }
            tr_resp = requests.put(
                f"{app_base}/edits/{edit_id}/tracks/{track}",
                headers=headers,
                json=release_body,
                timeout=30,
            )
            if tr_resp.ok:
                chosen_status = status_candidate
                print(f"[PLAY] Assigned versionCode={uploaded_vc} to '{track}' track (status={chosen_status})")
                break
            err_msg = _extract_error_message(tr_resp)
            if status_candidate == "completed" and "draft" in err_msg.lower():
                print(f"[PLAY] App is in draft state ({err_msg}); retrying with status='draft'...")
                continue
            raise RuntimeError(
                f"Update track '{track}' failed (HTTP {tr_resp.status_code}): {err_msg}"
            )

        # 5. Commit edit
        cm_resp = requests.post(f"{app_base}/edits/{edit_id}:commit", headers=headers, timeout=60)
        if not cm_resp.ok:
            err_msg = _extract_error_message(cm_resp)
            if "changesnotsentforreview" in err_msg.lower():
                cm_resp = requests.post(
                    f"{app_base}/edits/{edit_id}:commit",
                    params={"changesNotSentForReview": "true"},
                    headers=headers,
                    timeout=60,
                )
        if not cm_resp.ok:
            raise RuntimeError(
                f"Commit edit failed (HTTP {cm_resp.status_code}): {_extract_error_message(cm_resp)}"
            )

        status_out = "published" if chosen_status == "completed" else "draft"
        detail = f"v{version_name} (code {uploaded_vc}) -> {track} ({chosen_status})"
        print(f"[PLAY] SUCCESS: {detail}")
        return status_out, detail
    except Exception:
        _delete_edit()
        raise


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Upload signed .aab to Google Play Internal Testing.")
    ap.add_argument("--package", required=True, help="Android applicationId (e.g. com.defenderl663.gauge)")
    ap.add_argument("--aab", required=True, type=Path, help="Path to signed .aab file")
    ap.add_argument("--version-code", required=True, type=int, help="Integer versionCode")
    ap.add_argument("--version-name", required=True, help="Human-readable versionName (e.g. 0.9.2)")
    ap.add_argument("--track", default="internal", help="Google Play track (default: internal)")
    ap.add_argument("--release-notes", default="", help="Optional en-US release notes")
    ns = ap.parse_args(argv)

    sa_json = os.environ.get("GOOGLE_PLAY_SERVICE_ACCOUNT_JSON", "").strip()
    if not sa_json:
        print("[PLAY] Skipping upload (GOOGLE_PLAY_SERVICE_ACCOUNT_JSON secret not configured).")
        _write_gh_output("skipped_no_secret", "Secret not configured")
        return 0

    status, detail = upload_to_internal(
        package_name=ns.package,
        aab_path=ns.aab,
        version_code=ns.version_code,
        version_name=ns.version_name,
        sa_json_str=sa_json,
        track=ns.track,
        release_notes=ns.release_notes,
    )
    _write_gh_output(status, detail)
    return 0


if __name__ == "__main__":
    sys.exit(main())
