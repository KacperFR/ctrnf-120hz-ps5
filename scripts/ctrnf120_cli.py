#!/usr/bin/env python3
"""
CTR NF 120Hz / 120FPS PS5 14.xx Payload Sender & Remote Toggle CLI.

Usage:
  python scripts/ctrnf120_cli.py send   <PS5_IP> ctrnf120.elf [--port 9021]
  python scripts/ctrnf120_cli.py status <PS5_IP> [--ui-port 6120]
  python scripts/ctrnf120_cli.py toggle <PS5_IP> [--ui-port 6120]
  python scripts/ctrnf120_cli.py enable <PS5_IP> [--ui-port 6120]
  python scripts/ctrnf120_cli.py disable <PS5_IP> [--ui-port 6120]
  python scripts/ctrnf120_cli.py stop   <PS5_IP> [--ui-port 6120]
  python scripts/ctrnf120_cli.py config <PS5_IP> --fps 120 --hz120 1 --no-blur 1 --res1080p 0
"""

import argparse
import json
import socket
import sys
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path


def send_elf(ip: str, elf_path: Path, port: int) -> int:
    if not elf_path.is_file():
        print(f"[ERROR] ELF file not found: {elf_path}", file=sys.stderr)
        return 1

    data = elf_path.read_bytes()
    if not data.startswith(b"\x7fELF"):
        print(f"[WARN] {elf_path} does not start with ELF magic bytes", file=sys.stderr)

    print(f"[*] Sending {elf_path.name} ({len(data)} bytes) to {ip}:{port} ...")
    with socket.create_connection((ip, port), timeout=10) as sock:
        sock.sendall(data)
    print("[OK] Payload sent. Open http://{}:6120 for the Homebrew Control Panel.".format(ip))
    return 0


def http_call(ip: str, ui_port: int, method: str, path: str, form_data: dict | None = None) -> int:
    url = f"http://{ip}:{ui_port}{path}"
    body = None
    headers = {}
    if form_data is not None:
        body = urllib.parse.urlencode(form_data).encode("utf-8")
        headers["Content-Type"] = "application/x-www-form-urlencoded"

    req = urllib.request.Request(url, data=body, headers=headers, method=method)
    try:
        with urllib.request.urlopen(req, timeout=5) as resp:
            raw = resp.read().decode("utf-8", errors="replace")
            try:
                parsed = json.loads(raw)
                print(json.dumps(parsed, indent=2))
            except json.JSONDecodeError:
                print(raw)
            return 0
    except urllib.error.URLError as exc:
        print(f"[ERROR] Could not reach {url}: {exc}", file=sys.stderr)
        return 1


def main() -> int:
    parser = argparse.ArgumentParser(description="CTR NF 120Hz PS5 14.xx Payload CLI")
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_send = sub.add_parser("send", help="Send ctrnf120.elf to PS5 elfldr")
    p_send.add_argument("ip", help="PS5 IP address")
    p_send.add_argument("elf", type=Path, help="Path to compiled ctrnf120.elf")
    p_send.add_argument("--port", type=int, default=9021, help="PS5 elfldr TCP port (default: 9021)")

    for name in ("status", "toggle", "enable", "disable", "stop"):
        p = sub.add_parser(name, help=f"Call {name} on running PS5 daemon")
        p.add_argument("ip", help="PS5 IP address")
        p.add_argument("--ui-port", type=int, default=6120, help="Daemon HTTP port (default: 6120)")

    p_cfg = sub.add_parser("config", help="Update runtime patch options")
    p_cfg.add_argument("ip", help="PS5 IP address")
    p_cfg.add_argument("--ui-port", type=int, default=6120)
    p_cfg.add_argument("--fps", choices=("30", "60", "120"), help="Target framerate mode")
    p_cfg.add_argument("--hz120", type=int, choices=(0, 1), help="Force 120Hz output (0/1)")
    p_cfg.add_argument("--no-blur", type=int, choices=(0, 1), help="Disable motion blur (0/1)")
    p_cfg.add_argument("--res1080p", type=int, choices=(0, 1), help="1080p performance mode (0/1)")
    p_cfg.add_argument("--notify", type=int, choices=(0, 1), help="PS5 toast notifications (0/1)")

    args = parser.parse_args()

    if args.cmd == "send":
        return send_elf(args.ip, args.elf, args.port)
    if args.cmd == "status":
        return http_call(args.ip, args.ui_port, "GET", "/api/status")
    if args.cmd in ("toggle", "enable", "disable", "stop"):
        return http_call(args.ip, args.ui_port, "POST", f"/api/{args.cmd}", {})
    if args.cmd == "config":
        fps_map = {"30": "0", "60": "1", "120": "2"}
        data = {}
        if args.fps is not None:
            data["fps_mode"] = fps_map[args.fps]
        if args.hz120 is not None:
            data["force_120hz"] = str(args.hz120)
        if args.no_blur is not None:
            data["disable_motion_blur"] = str(args.no_blur)
        if args.res1080p is not None:
            data["perf_1080p"] = str(args.res1080p)
        if args.notify is not None:
            data["notifications"] = str(args.notify)
        if not data:
            print("[ERROR] Provide at least one option (--fps, --hz120, --no-blur, --res1080p, --notify)")
            return 1
        return http_call(args.ip, args.ui_port, "POST", "/api/config", data)

    return 1


if __name__ == "__main__":
    raise SystemExit(main())
