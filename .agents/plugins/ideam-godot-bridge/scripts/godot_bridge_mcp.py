"""Zero-dependency Python 3.14 stdio MCP server for Ideam Agent Bridge (Godot 4.7)."""

from __future__ import annotations

import json
import os
import socket
import subprocess
import sys
from pathlib import Path
from typing import Any

WORKSPACE_ROOT = Path(
    os.environ.get("IDEAM_WORKSPACE_ROOT", str(Path(__file__).resolve().parents[4]))
).resolve()
GODOT_PROJECT_DIR = WORKSPACE_ROOT / "godot-project"
SCRATCH_DIR = GODOT_PROJECT_DIR / ".agent_tmp"
LIVE_LOG_PATH = WORKSPACE_ROOT / "godot_live.log"
LAUNCH_SCRIPT_PATH = WORKSPACE_ROOT / "scripts" / "launch_godot.ps1"

EDITOR_PORT = int(os.environ.get("IDEAM_AGENT_BRIDGE_PORT", "47777"))
RUNTIME_PORT = int(os.environ.get("IDEAM_AGENT_RUNTIME_PORT", "47778"))
HOST = "127.0.0.1"


def _port_for_target(target: str) -> int:
    return RUNTIME_PORT if target == "runtime" else EDITOR_PORT


def _rpc_godot(target: str, method: str, params: dict[str, Any] | None = None, timeout: float = 4.0) -> dict[str, Any]:
    port = _port_for_target(target)
    payload = json.dumps({"jsonrpc": "2.0", "id": 1, "method": method, "params": params or {}}) + "\n"
    try:
        with socket.create_connection((HOST, port), timeout=timeout) as sock:
            sock.settimeout(timeout)
            sock.sendall(payload.encode("utf-8"))
            chunks: list[bytes] = []
            while True:
                data = sock.recv(65536)
                if not data:
                    break
                chunks.append(data)
                if b"\n" in data:
                    break
        raw = b"".join(chunks).decode("utf-8", errors="replace").splitlines()
        if not raw:
            return {"ok": False, "error": f"Empty response from Godot {target} bridge on {HOST}:{port}"}
        resp = json.loads(raw[0])
        if "error" in resp:
            return {"ok": False, "target": target, "error": resp["error"]}
        return {"ok": True, "target": target, "result": resp.get("result")}
    except OSError as exc:
        return {
            "ok": False,
            "offline": True,
            "target": target,
            "port": port,
            "error": f"Godot {target} bridge unreachable at {HOST}:{port} ({exc})",
        }


def _read_live_log_tail(limit: int = 120, only_errors: bool = False) -> dict[str, Any]:
    if not LIVE_LOG_PATH.exists():
        return {"exists": False, "path": str(LIVE_LOG_PATH), "lines": []}
    lines = LIVE_LOG_PATH.read_text(encoding="utf-8", errors="replace").splitlines()
    if only_errors:
        lines = [ln for ln in lines if "ERROR" in ln or "WARNING" in ln or "SCRIPT ERROR" in ln or "at:" in ln]
    tail = lines[-max(1, limit):]
    return {"exists": True, "path": str(LIVE_LOG_PATH), "line_count": len(tail), "lines": tail}


def _read_local_notes_and_snapshot(limit: int = 25, clear: bool = False) -> dict[str, Any]:
    notes_file = SCRATCH_DIR / "user_notes.jsonl"
    snap_file = SCRATCH_DIR / "user_snapshot.json"
    notes: list[dict[str, Any]] = []
    if notes_file.exists():
        raw_lines = [ln for ln in notes_file.read_text(encoding="utf-8", errors="replace").splitlines() if ln.strip()]
        for ln in raw_lines[-max(1, limit):]:
            try:
                notes.append(json.loads(ln))
            except json.JSONDecodeError:
                notes.append({"raw": ln})
        if clear:
            notes_file.write_text("", encoding="utf-8")

    snapshot: dict[str, Any] = {}
    if snap_file.exists():
        try:
            snapshot = json.loads(snap_file.read_text(encoding="utf-8", errors="replace"))
        except json.JSONDecodeError:
            snapshot = {"error": "Failed to parse user_snapshot.json"}

    return {"source": "offline_scratch", "notes": notes, "snapshot": snapshot}


def _tool_godot_status(_args: dict[str, Any]) -> dict[str, Any]:
    editor = _rpc_godot("editor", "ping", timeout=1.5)
    runtime = _rpc_godot("runtime", "ping", timeout=1.5)
    notes_info = _read_local_notes_and_snapshot(limit=5, clear=False)
    return {
        "editor_bridge": editor,
        "runtime_bridge": runtime,
        "live_log": {
            "exists": LIVE_LOG_PATH.exists(),
            "path": str(LIVE_LOG_PATH),
            "size_bytes": LIVE_LOG_PATH.stat().st_size if LIVE_LOG_PATH.exists() else 0,
        },
        "user_notes_count": len(notes_info["notes"]),
        "has_user_snapshot": bool(notes_info["snapshot"]),
    }


def _read_last_session_logs(limit: int = 100, only_errors: bool = False) -> dict[str, Any]:
    logs_file = SCRATCH_DIR / "last_session_logs.json"
    if not logs_file.exists():
        return {"exists": False, "path": str(logs_file), "entries": []}
    try:
        data = json.loads(logs_file.read_text(encoding="utf-8", errors="replace"))
    except json.JSONDecodeError:
        return {"exists": True, "path": str(logs_file), "error": "Failed to parse last_session_logs.json"}
    entries_wrap = data.get("entries", {})
    raw_entries = entries_wrap.get("entries", []) if isinstance(entries_wrap, dict) else []
    if only_errors:
        raw_entries = [e for e in raw_entries if isinstance(e, dict) and e.get("is_error")]
    return {
        "exists": True,
        "path": str(logs_file),
        "timestamp_iso": data.get("timestamp_iso", ""),
        "reason": data.get("reason", ""),
        "error_count": data.get("error_count", 0),
        "total_error_count": data.get("total_error_count", 0),
        "entries": raw_entries[-max(1, limit):],
    }


def _tool_godot_get_logs(args: dict[str, Any]) -> dict[str, Any]:
    target = str(args.get("target", "editor"))
    limit = int(args.get("limit", 100))
    only_errors = bool(args.get("only_errors", False))
    since_seq = int(args.get("since_seq", 0))
    if target == "file":
        return {"ok": True, "source": "godot_live.log", **_read_live_log_tail(limit, only_errors)}
    res = _rpc_godot(target, "get_logs", {"since_seq": since_seq, "limit": limit, "only_errors": only_errors})
    if res.get("offline"):
        res["fallback_last_session_logs"] = _read_last_session_logs(limit, only_errors)
        res["fallback_live_log"] = _read_live_log_tail(limit, only_errors)
    return res


def _tool_godot_scene_tree(args: dict[str, Any]) -> dict[str, Any]:
    target = str(args.get("target", "editor"))
    return _rpc_godot(
        target,
        "get_scene_tree",
        {
            "root_path": args.get("root_path", ""),
            "max_depth": int(args.get("max_depth", 6)),
            "class_filter": args.get("class_filter", ""),
            "name_filter": args.get("name_filter", ""),
        },
    )


def _tool_godot_selection(_args: dict[str, Any]) -> dict[str, Any]:
    return _rpc_godot("editor", "get_selection")


def _tool_godot_inspect_node(args: dict[str, Any]) -> dict[str, Any]:
    target = str(args.get("target", "editor"))
    return _rpc_godot(
        target,
        "inspect_node",
        {
            "node_path": args.get("node_path", ""),
            "include_signals": bool(args.get("include_signals", True)),
            "include_methods": bool(args.get("include_methods", False)),
        },
    )


def _tool_godot_inspect_class(args: dict[str, Any]) -> dict[str, Any]:
    target = str(args.get("target", "editor"))
    return _rpc_godot(target, "inspect_class", {"class_name": args.get("class_name", "")})


def _tool_godot_list_classes(args: dict[str, Any]) -> dict[str, Any]:
    target = str(args.get("target", "editor"))
    return _rpc_godot(
        target,
        "list_classes",
        {
            "prefix": args.get("prefix", ""),
            "contains": args.get("contains", ""),
            "base_class": args.get("base_class", ""),
            "limit": int(args.get("limit", 200)),
        },
    )


def _tool_godot_ideam_telemetry(args: dict[str, Any]) -> dict[str, Any]:
    target = str(args.get("target", "editor"))
    return _rpc_godot(target, "get_ideam_telemetry")


def _tool_godot_capture_viewport(args: dict[str, Any]) -> dict[str, Any]:
    target = str(args.get("target", "editor"))
    return _rpc_godot(
        target,
        "capture_viewport",
        {
            "view": args.get("view", "3d"),
            "filename": args.get("filename", f"{target}_capture.png"),
        },
    )


def _tool_godot_user_notes(args: dict[str, Any]) -> dict[str, Any]:
    limit = int(args.get("limit", 25))
    clear = bool(args.get("clear", False))
    res = _rpc_godot("editor", "get_user_notes", {"limit": limit, "clear": clear}, timeout=1.5)
    if res.get("offline"):
        return {"ok": True, **_read_local_notes_and_snapshot(limit=limit, clear=clear)}
    return res


def _tool_godot_editor_action(args: dict[str, Any]) -> dict[str, Any]:
    action = str(args.get("action", ""))
    params = args.get("params", {}) if isinstance(args.get("params"), dict) else {}
    return _rpc_godot("editor", action, params)


def _tool_godot_runtime_action(args: dict[str, Any]) -> dict[str, Any]:
    action = str(args.get("action", ""))
    params = args.get("params", {}) if isinstance(args.get("params"), dict) else {}
    return _rpc_godot("runtime", action, params)


def _tool_godot_headless_smoke_check(_args: dict[str, Any]) -> dict[str, Any]:
    if not LAUNCH_SCRIPT_PATH.exists():
        return {"ok": False, "error": f"Launch script missing: {LAUNCH_SCRIPT_PATH}"}
    proc = subprocess.run(
        [
            "powershell",
            "-ExecutionPolicy",
            "Bypass",
            "-File",
            str(LAUNCH_SCRIPT_PATH),
            "-Mode",
            "headless-check",
        ],
        cwd=str(WORKSPACE_ROOT),
        capture_output=True,
        text=True,
        timeout=60,
    )
    smoke_json: dict[str, Any] | None = None
    for line in proc.stdout.splitlines():
        if line.startswith("IDEAM_SMOKE_CHECK_JSON:"):
            raw = line.split("IDEAM_SMOKE_CHECK_JSON:", 1)[1].strip()
            try:
                smoke_json = json.loads(raw)
            except json.JSONDecodeError:
                pass
    return {
        "ok": proc.returncode == 0,
        "exit_code": proc.returncode,
        "report": smoke_json,
        "stdout_tail": proc.stdout.splitlines()[-40:],
        "stderr_tail": proc.stderr.splitlines()[-20:],
        "live_log_path": str(LIVE_LOG_PATH),
    }


TOOLS: list[dict[str, Any]] = [
    {
        "name": "godot_status",
        "description": "Check live Editor (:47777) and Runtime (:47778) Agent Bridge connections, godot_live.log, and user notes/snapshots.",
        "inputSchema": {"type": "object", "properties": {}},
    },
    {
        "name": "godot_get_logs",
        "description": "Fetch live Godot log/error ring-buffer entries (or fallback to godot_live.log when offline).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": {"type": "string", "enum": ["editor", "runtime", "file"], "default": "editor"},
                "since_seq": {"type": "integer", "default": 0},
                "limit": {"type": "integer", "default": 100},
                "only_errors": {"type": "boolean", "default": False},
            },
        },
    },
    {
        "name": "godot_scene_tree",
        "description": "Dump the edited or running SceneTree with optional depth, class, and name filters.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": {"type": "string", "enum": ["editor", "runtime"], "default": "editor"},
                "root_path": {"type": "string", "default": ""},
                "max_depth": {"type": "integer", "default": 6},
                "class_filter": {"type": "string", "default": ""},
                "name_filter": {"type": "string", "default": ""},
            },
        },
    },
    {
        "name": "godot_selection",
        "description": "Get currently selected nodes in the Godot Editor.",
        "inputSchema": {"type": "object", "properties": {}},
    },
    {
        "name": "godot_inspect_node",
        "description": "Inspect properties, script, and connected signals on a node (defaults to current selection or scene root).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": {"type": "string", "enum": ["editor", "runtime"], "default": "editor"},
                "node_path": {"type": "string", "default": ""},
                "include_signals": {"type": "boolean", "default": True},
                "include_methods": {"type": "boolean", "default": False},
            },
        },
    },
    {
        "name": "godot_inspect_class",
        "description": "Inspect ClassDB properties, methods, signals, and enums for a Godot or Ideam GDExtension class.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": {"type": "string", "enum": ["editor", "runtime"], "default": "editor"},
                "class_name": {"type": "string"},
            },
            "required": ["class_name"],
        },
    },
    {
        "name": "godot_list_classes",
        "description": "List matching classes from Godot's live ClassDB.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": {"type": "string", "enum": ["editor", "runtime"], "default": "editor"},
                "prefix": {"type": "string", "default": ""},
                "contains": {"type": "string", "default": ""},
                "base_class": {"type": "string", "default": ""},
                "limit": {"type": "integer", "default": 200},
            },
        },
    },
    {
        "name": "godot_ideam_telemetry",
        "description": "Collect Ideam 6-pack GDExtension load status, MemoryManager stats, enabled plugins, and Godot Performance monitors.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": {"type": "string", "enum": ["editor", "runtime"], "default": "editor"},
            },
        },
    },
    {
        "name": "godot_capture_viewport",
        "description": "Capture a Godot editor (3d/2d/editor) or runtime viewport PNG to godot-project/.agent_tmp/ for visual inspection.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": {"type": "string", "enum": ["editor", "runtime"], "default": "editor"},
                "view": {"type": "string", "enum": ["3d", "2d", "editor"], "default": "3d"},
                "filename": {"type": "string", "default": "capture.png"},
            },
        },
    },
    {
        "name": "godot_user_notes",
        "description": "Read notes and snapshots dropped by the user from Godot's Agent Bridge dock (works online or offline).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "limit": {"type": "integer", "default": 25},
                "clear": {"type": "boolean", "default": False},
            },
        },
    },
    {
        "name": "godot_editor_action",
        "description": "Run an interactive Editor action (open_scene, select_node, play_scene, stop_scene, rescan_filesystem, eval_expression). Blocked unless Interactive mode is enabled in Godot.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "action": {
                    "type": "string",
                    "enum": ["open_scene", "select_node", "play_scene", "stop_scene", "rescan_filesystem", "eval_expression"],
                },
                "params": {"type": "object", "default": {}},
            },
            "required": ["action"],
        },
    },
    {
        "name": "godot_runtime_action",
        "description": "Run an interactive Runtime action (set_paused, change_scene, eval_expression). Blocked unless Interactive mode is enabled in Godot.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "action": {
                    "type": "string",
                    "enum": ["set_paused", "change_scene", "eval_expression"],
                },
                "params": {"type": "object", "default": {}},
            },
            "required": ["action"],
        },
    },
    {
        "name": "godot_headless_smoke_check",
        "description": "Launch Godot 4.7.2 headless via scripts/launch_godot.ps1 to verify all 6 GDExtension packs load and log output to godot_live.log.",
        "inputSchema": {"type": "object", "properties": {}},
    },
]

TOOL_HANDLERS = {
    "godot_status": _tool_godot_status,
    "godot_get_logs": _tool_godot_get_logs,
    "godot_scene_tree": _tool_godot_scene_tree,
    "godot_selection": _tool_godot_selection,
    "godot_inspect_node": _tool_godot_inspect_node,
    "godot_inspect_class": _tool_godot_inspect_class,
    "godot_list_classes": _tool_godot_list_classes,
    "godot_ideam_telemetry": _tool_godot_ideam_telemetry,
    "godot_capture_viewport": _tool_godot_capture_viewport,
    "godot_user_notes": _tool_godot_user_notes,
    "godot_editor_action": _tool_godot_editor_action,
    "godot_runtime_action": _tool_godot_runtime_action,
    "godot_headless_smoke_check": _tool_godot_headless_smoke_check,
}


def _send(obj: dict[str, Any]) -> None:
    sys.stdout.write(json.dumps(obj) + "\n")
    sys.stdout.flush()


def _handle_message(msg: dict[str, Any]) -> None:
    method = msg.get("method")
    req_id = msg.get("id")
    params = msg.get("params") or {}

    if req_id is None:
        return

    if method == "initialize":
        proto = params.get("protocolVersion") or "2024-11-05"
        _send({
            "jsonrpc": "2.0",
            "id": req_id,
            "result": {
                "protocolVersion": proto,
                "capabilities": {"tools": {"listChanged": False}},
                "serverInfo": {"name": "ideam-godot-bridge", "version": "1.0.0"},
            },
        })
        return

    if method == "ping":
        _send({"jsonrpc": "2.0", "id": req_id, "result": {}})
        return

    if method == "tools/list":
        _send({"jsonrpc": "2.0", "id": req_id, "result": {"tools": TOOLS}})
        return

    if method == "tools/call":
        name = params.get("name", "")
        arguments = params.get("arguments") or {}
        handler = TOOL_HANDLERS.get(name)
        if handler is None:
            _send({
                "jsonrpc": "2.0",
                "id": req_id,
                "error": {"code": -32601, "message": f"Unknown tool: {name}"},
            })
            return
        try:
            result = handler(arguments)
            is_err = isinstance(result, dict) and result.get("ok") is False and not result.get("offline")
            _send({
                "jsonrpc": "2.0",
                "id": req_id,
                "result": {
                    "content": [{"type": "text", "text": json.dumps(result, indent=2)}],
                    "isError": bool(is_err),
                },
            })
        except Exception as exc:
            _send({
                "jsonrpc": "2.0",
                "id": req_id,
                "result": {
                    "content": [{"type": "text", "text": f"Tool execution error: {exc}"}],
                    "isError": True,
                },
            })
        return

    _send({
        "jsonrpc": "2.0",
        "id": req_id,
        "error": {"code": -32601, "message": f"Method not found: {method}"},
    })


def main() -> int:
    for line in sys.stdin:
        stripped = line.lstrip("\ufeff").strip()
        if not stripped:
            continue
        try:
            msg = json.loads(stripped)
        except json.JSONDecodeError as exc:
            print(f"[ideam-godot-bridge] JSON parse error: {exc}", file=sys.stderr)
            continue
        if isinstance(msg, dict):
            _handle_message(msg)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
