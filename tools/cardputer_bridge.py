#!/usr/bin/env python3
"""Bridge Claude Code hooks to the SuperBuddy Cardputer-ADV BLE firmware.

The firmware exposes a Nordic UART Service peripheral. Claude Desktop normally
acts as the central device; this bridge provides the missing host side for
Claude Code by exposing a localhost HTTP hook endpoint.
"""

from __future__ import annotations

import argparse
import asyncio
import json
import sys
import threading
import time
import uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import Any


NUS_SERVICE_UUID = "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
NUS_RX_UUID = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"  # host writes to device
NUS_TX_UUID = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"  # device notifies host


def compact_json(data: dict[str, Any]) -> bytes:
    return (json.dumps(data, separators=(",", ":"), ensure_ascii=True) + "\n").encode("utf-8")


def short_text(value: Any, limit: int = 140) -> str:
    if value is None:
        return ""
    if isinstance(value, str):
        text = value
    else:
        text = json.dumps(value, ensure_ascii=False, separators=(",", ":"))
    text = " ".join(text.replace("\r", " ").replace("\n", " ").split())
    if len(text) > limit:
        text = text[: limit - 1] + "..."
    return text


def describe_tool(payload: dict[str, Any]) -> tuple[str, str]:
    tool = str(payload.get("tool_name") or "tool")
    tool_input = payload.get("tool_input") or {}
    if tool == "Bash" and isinstance(tool_input, dict):
        return tool, short_text(tool_input.get("description") or tool_input.get("command"))
    if isinstance(tool_input, dict):
        for key in ("file_path", "path", "url", "query", "pattern", "command", "description"):
            if key in tool_input:
                return tool, short_text(tool_input.get(key))
    return tool, short_text(tool_input)


class SuperBuddyBridge:
    def __init__(self, name_prefix: str, approval_timeout: float) -> None:
        self.name_prefix = name_prefix
        self.approval_timeout = approval_timeout
        self.client: Any = None
        self.connected = False
        self.device_name = ""
        self.rx_buffer = bytearray()
        self.pending: dict[str, asyncio.Future[str]] = {}
        self.lock = asyncio.Lock()
        self.active_prompt: dict[str, str] | None = None
        self.total_events = 0
        self.running = 0
        self.waiting = 0
        self.tokens = 0
        self.msg = "SuperBuddy bridge ready"

    async def run_ble_forever(self) -> None:
        try:
            from bleak import BleakClient, BleakScanner
        except ImportError:
            print("Missing dependency: bleak. Install it with `python -m pip install bleak`.", file=sys.stderr)
            while True:
                await asyncio.sleep(3600)

        while True:
            try:
                print(f"[ble] scanning for {self.name_prefix}*")
                device = await BleakScanner.find_device_by_filter(
                    lambda dev, adv: bool(dev.name and dev.name.startswith(self.name_prefix)),
                    timeout=20.0,
                    service_uuids=[NUS_SERVICE_UUID],
                )
                if device is None:
                    await asyncio.sleep(2)
                    continue

                self.device_name = device.name or str(device.address)
                print(f"[ble] connecting to {self.device_name}")
                async with BleakClient(device, disconnected_callback=self._on_disconnect) as client:
                    self.client = client
                    self.connected = True
                    await client.start_notify(NUS_TX_UUID, self._on_notify)
                    print(f"[ble] connected to {self.device_name}")
                    await self.send_heartbeat("Claude Code linked")

                    while client.is_connected:
                        await self.send_heartbeat()
                        await asyncio.sleep(2)
            except Exception as exc:  # BLE stacks differ across OSes; keep retrying.
                print(f"[ble] {exc}", file=sys.stderr)
                await asyncio.sleep(3)
            finally:
                self.connected = False
                self.client = None
                self._cancel_pending("disconnect")

    def _on_disconnect(self, _: Any) -> None:
        self.connected = False
        self.client = None
        self._cancel_pending("disconnect")
        print("[ble] disconnected")

    def _cancel_pending(self, decision: str) -> None:
        for fut in list(self.pending.values()):
            if not fut.done():
                fut.set_result(decision)
        self.pending.clear()

    def _on_notify(self, _: Any, data: bytearray) -> None:
        self.rx_buffer.extend(data)
        while b"\n" in self.rx_buffer:
            raw, _, rest = self.rx_buffer.partition(b"\n")
            self.rx_buffer = bytearray(rest)
            line = raw.strip()
            if line:
                self._handle_device_line(line)

    def _handle_device_line(self, line: bytes) -> None:
        try:
            data = json.loads(line.decode("utf-8"))
        except json.JSONDecodeError:
            print(f"[device] {line!r}")
            return

        if data.get("cmd") == "permission":
            prompt_id = str(data.get("id") or "")
            decision = str(data.get("decision") or "")
            fut = self.pending.pop(prompt_id, None)
            if fut and not fut.done():
                fut.set_result(decision)
            print(f"[device] permission {prompt_id}: {decision}")
            return

        print(f"[device] {data}")

    async def write_line(self, data: dict[str, Any]) -> bool:
        if not self.connected or self.client is None:
            return False
        payload = compact_json(data)
        try:
            for offset in range(0, len(payload), 160):
                await self.client.write_gatt_char(NUS_RX_UUID, payload[offset : offset + 160], response=False)
                await asyncio.sleep(0.01)
            return True
        except Exception as exc:
            print(f"[ble] write failed: {exc}", file=sys.stderr)
            self.connected = False
            return False

    async def send_heartbeat(self, message: str | None = None, prompt: dict[str, str] | None = None) -> bool:
        if message:
            self.msg = message
        heartbeat: dict[str, Any] = {
            "total": self.total_events,
            "running": self.running,
            "waiting": self.waiting,
            "msg": short_text(self.msg, 90),
            "tokens": self.tokens,
            "tokens_today": self.tokens,
        }
        effective_prompt = prompt if prompt is not None else self.active_prompt
        if effective_prompt:
            heartbeat["prompt"] = effective_prompt
        return await self.write_line(heartbeat)

    async def record_hook(self, payload: dict[str, Any]) -> dict[str, Any]:
        event = str(payload.get("hook_event_name") or "hook")
        self.total_events += 1
        self.tokens += max(1, len(json.dumps(payload, ensure_ascii=False)) // 4)

        if event == "Notification":
            self.msg = short_text(payload.get("message") or payload.get("title") or "Claude Code notification", 90)
        elif event == "PostToolUse":
            tool, hint = describe_tool(payload)
            self.msg = short_text(f"{tool} done: {hint}", 90)
        elif event == "PostToolUseFailure":
            tool, hint = describe_tool(payload)
            self.msg = short_text(f"{tool} failed: {hint}", 90)
        elif event == "Stop":
            self.msg = "Claude Code turn finished"

        await self.send_heartbeat()
        return {}

    async def request_permission(self, payload: dict[str, Any]) -> dict[str, Any]:
        if not self.connected:
            print("[hook] no Cardputer connected; falling back to Claude Code UI")
            return {}

        tool, hint = describe_tool(payload)
        prompt_id = uuid.uuid4().hex[:12]
        prompt = {"id": prompt_id, "tool": short_text(tool, 28), "hint": short_text(hint, 150)}
        fut: asyncio.Future[str] = asyncio.get_running_loop().create_future()
        self.pending[prompt_id] = fut
        self.waiting += 1
        self.msg = f"Approval needed: {tool}"

        async with self.lock:
            self.active_prompt = prompt
            await self.send_heartbeat(prompt=prompt)
            try:
                decision = await asyncio.wait_for(fut, timeout=self.approval_timeout)
            except asyncio.TimeoutError:
                decision = "timeout"
            finally:
                self.active_prompt = None
                self.pending.pop(prompt_id, None)
                self.waiting = max(0, self.waiting - 1)
                await self.send_heartbeat("Claude Code linked")

        if decision == "once":
            print(f"[hook] allowed {tool}: {hint}")
            return {
                "hookSpecificOutput": {
                    "hookEventName": "PermissionRequest",
                    "decision": {"behavior": "allow"},
                }
            }

        if decision == "deny":
            print(f"[hook] denied {tool}: {hint}")
            return {
                "hookSpecificOutput": {
                    "hookEventName": "PermissionRequest",
                    "decision": {
                        "behavior": "deny",
                        "message": "Denied from SuperBuddy",
                    },
                }
            }

        print(f"[hook] {decision}; falling back to Claude Code UI")
        return {}


class HookServer(ThreadingHTTPServer):
    bridge: SuperBuddyBridge
    loop: asyncio.AbstractEventLoop


class HookHandler(BaseHTTPRequestHandler):
    server: HookServer

    def log_message(self, fmt: str, *args: Any) -> None:
        print(f"[http] {self.address_string()} {fmt % args}")

    def do_GET(self) -> None:
        if self.path != "/health":
            self.send_error(404)
            return
        bridge = self.server.bridge
        self._send_json(
            {
                "ok": True,
                "connected": bridge.connected,
                "device": bridge.device_name,
                "prefix": bridge.name_prefix,
            }
        )

    def do_POST(self) -> None:
        if self.path != "/hooks/claude-code":
            self.send_error(404)
            return

        length = int(self.headers.get("content-length") or "0")
        try:
            payload = json.loads(self.rfile.read(length).decode("utf-8") or "{}")
        except json.JSONDecodeError:
            self.send_error(400, "invalid JSON")
            return

        event = str(payload.get("hook_event_name") or "")
        if event == "PermissionRequest":
            future = asyncio.run_coroutine_threadsafe(self.server.bridge.request_permission(payload), self.server.loop)
        else:
            future = asyncio.run_coroutine_threadsafe(self.server.bridge.record_hook(payload), self.server.loop)

        try:
            result = future.result(timeout=self.server.bridge.approval_timeout + 5)
        except Exception as exc:
            print(f"[http] hook failed: {exc}", file=sys.stderr)
            result = {}
        self._send_json(result)

    def _send_json(self, data: dict[str, Any]) -> None:
        body = json.dumps(data, separators=(",", ":"), ensure_ascii=True).encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


async def main_async(args: argparse.Namespace) -> None:
    bridge = SuperBuddyBridge(args.name_prefix, args.approval_timeout)
    loop = asyncio.get_running_loop()
    httpd = HookServer((args.host, args.port), HookHandler)
    httpd.bridge = bridge
    httpd.loop = loop

    thread = threading.Thread(target=httpd.serve_forever, name="hook-http", daemon=True)
    thread.start()
    print(f"[http] listening on http://{args.host}:{args.port}/hooks/claude-code")
    print("[hint] SuperBuddy approval: Enter=allow once, Del/Esc=deny")

    try:
        await bridge.run_ble_forever()
    finally:
        httpd.shutdown()


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Claude Code to SuperBuddy Cardputer-ADV BLE bridge")
    parser.add_argument("--host", default="127.0.0.1", help="HTTP hook bind address")
    parser.add_argument("--port", type=int, default=8765, help="HTTP hook port")
    parser.add_argument("--name-prefix", default="Claude-", help="BLE advertised device name prefix")
    parser.add_argument("--approval-timeout", type=float, default=90.0, help="seconds to wait for Cardputer approval")
    return parser.parse_args()


def main() -> None:
    try:
        asyncio.run(main_async(parse_args()))
    except KeyboardInterrupt:
        print("\n[exit] bridge stopped")


if __name__ == "__main__":
    main()
