#!/usr/bin/env python3
"""Run the four v3.5.1 live console takes against an absolute narration clock."""

import argparse
import math
import os
import random
import select
import shutil
import subprocess
import sys
import termios
import time
import tty
from contextlib import contextmanager
from pathlib import Path

ROOT = Path(__file__).resolve().parent
BIN = ROOT / "build" / "codex_naturalis"
START = [0, 315, 410, 445, 520]
TITLES = ["单人挑战 Tybor", "双人同机", "三人扩展局", "四人标准局"]
FILES = ["01-solo", "02-local", "03-chronicles", "04-final"]
# Start times in seconds. The last responses stay visible until the next scene.
TIMES = [
    [
        25,
        30,
        34,
        45,
        56,
        65,
        80,
        96,
        110,
        129,
        145,
        164,
        175,
        183,
        191,
        195,
        199,
        204,
        208,
        218,
        220,
        224,
        228,
    ]
    + [235 + i * 0.83 for i in range(18)]
    + [254, 262, 270, 280, 289],
    [
        317,
        320,
        324,
        327,
        333,
        337,
        343,
        352,
        356,
        361,
        365,
        369,
        373,
        380,
        385,
        391,
        396,
        399,
        403,
    ],
    [411, 415, 417, 419, 420, 422, 423, 425],
    [447, 449, 451, 452, 454, 455, 457, 458, 460],
]
# Stop after these genuine output lines. Wait until the specified time to resume.
HOLDS = {
    (0, 4): [("First player: A", 59)],
    (0, 10): [("You drew #39", 150)],
    (0, 12): [("Restored (Round 1, Draw)", 182)],
    (0, 13): [("Restored (Round 2, Place)", 190)],
    (0, 21): [("First player: A", 226)],
    (0, 40): [("Round 11 | Regular", 253)],
    (0, 41): [("Score target reached (20)", 261)],
    (0, 42): [("Round 12 | Final round!", 269)],
    (0, 45): [("printed points only | +3 pts", 293)],
    (1, 12): [("First player: Mei", 379)],
    (1, 17): [("Round 1 | Regular | Lin", 402)],
    (2, 7): [("First player: G", 429), ("G placed #206", 435)],
    (3, 8): [
        ("First player: G", 464),
        ("Score target reached (20)", 470),
        ("H drew from Gold slot A", 474),
        ("H drew from Resource slot A", 480),
    ],
}
EXPECT = {
    (0, 5): "rating 5.2",
    (0, 6): "Missing | 2 Insect",
    (0, 7): "That coordinate is occupied.",
    (0, 8): "-1 Fungi +1 Insect",
    (0, 9): "Placed Insect Gold 74",
    (0, 10): "Tybor took Plant Resource 15",
    (0, 11): "Projected total: 0",
    (0, 14): "Saved match 'demo'",
    (0, 17): "Step 5/5",
    (0, 18): "5. Rival took turn",
    (0, 22): "p 39 f 2 -2",
    (0, 43): "final gain 3.0",
    (0, 45): [
        "total 29 | immediate 21",
        "Tybor | total 23",
        "Winner | A",
        "Full Codex",
    ],
    (1, 3): "Duplicate name",
    (1, 6): "declined by Lin",
    (1, 14): "Placed Fungi Resource 8 | +1",
    (1, 18): "Mei (Blue) [FIRST] | 1",
    (2, 0): "Expansion: Forest Chronicles",
    (2, 7): ["Animal diamond", "total 24", "total 8", "total 4", "Winner | H"],
    (3, 8): [
        "K placed #49",
        "H placed #77",
        "H (Red) | total 29",
        "K (Yellow) | total 25",
        "Winner | H",
    ],
}
CLEAR = "\033[2J\033[H"
RESET = "\033[0m"
FOCUS = (
    "Missing |",
    "That coordinate",
    "[2] (1, -1)",
    "Placed Insect Gold 74",
    "Tybor took",
    "Restored (Round",
    "Score target reached",
    "Final round!",
    "Winner |",
    "Duplicate name",
    "Undo/redo disabled",
    "First player:",
    "G placed #206",
    "Animal diamond",
    "K placed #49",
    "H placed #58",
    "H placed #77",
    " | total ",
    "Full Codex",
    "Projected total:",
    "Step 5/5",
)


def inputs(scene):
    lines = (ROOT / "inputs" / (FILES[scene] + ".txt")).read_text().splitlines()
    if scene == 0:
        skip = (ROOT / "inputs/solo-rounds-02-10.txt").read_text().splitlines()
        lines = lines[:23] + skip + [lines[i] for i in (59, 61, 62, 63, 65)]
    else:
        lines = lines[: -2 if scene == 1 else -1]
    if len(lines) != len(TIMES[scene]):
        raise ValueError("输入文件和时间轴不匹配")
    return lines


class Clock:
    def __init__(self, speed, start, interactive):
        self.speed = speed
        self.base = time.monotonic() - start / speed
        self.interactive = interactive

    def wait(self, target):
        deadline = self.base + target / self.speed
        while time.monotonic() < deadline:
            left = max(0, deadline - time.monotonic())
            if not self.interactive:
                time.sleep(left)
                return
            if not select.select([sys.stdin], [], [], left)[0]:
                return
            key = os.read(0, 1)
            if key in (b"q", b"Q", b""):
                raise KeyboardInterrupt
            if key == b" ":
                before = time.monotonic()
                while True:
                    key = os.read(0, 1)
                    if key in (b"q", b"Q", b""):
                        raise KeyboardInterrupt
                    if key == b" ":
                        break
                paused = time.monotonic() - before
                self.base += paused
                deadline += paused


@contextmanager
def keyboard(active):
    if not active:
        yield
        return
    original = termios.tcgetattr(0)
    try:
        tty.setcbreak(0)
        yield
    finally:
        termios.tcsetattr(0, termios.TCSADRAIN, original)
        print(RESET + "\033[?25h", end="", flush=True)


def receive(proc):
    buf = bytearray()
    limit = time.monotonic() + 10
    while not buf.endswith(b" > "):
        if not select.select([proc.stdout], [], [], max(0, limit - time.monotonic()))[
            0
        ]:
            raise RuntimeError("等待游戏提示符超时")
        part = os.read(proc.stdout.fileno(), 65536)
        if not part:
            raise RuntimeError("游戏意外结束：" + buf.decode(errors="replace")[-250:])
        buf.extend(part)
    return buf.decode()


def send(proc, command, display, clock, at, rng, rapid):
    cursor = at
    for ch in command:
        if display:
            clock.wait(cursor)
            print("\033[1;36m" + ch + RESET, end="", flush=True)
        proc.stdin.write(ch.encode())
        cursor += rng.uniform(0.028, 0.044) if rapid else rng.uniform(0.068, 0.108)
    if display:
        clock.wait(cursor + (0.06 if rapid else 0.23))
        print(flush=True)
    proc.stdin.write(b"\n")


def show(data, clock, stops, display, auto=False):
    lines = data.splitlines(keepends=True)
    pending = list(stops)
    for line in lines:
        if display:
            style = "\033[1;33m" if line.strip().startswith(FOCUS) else ""
            print(style + line + (RESET if style else ""), end="", flush=True)
        if pending and pending[0][0] in line:
            _, resume = pending.pop(0)
            if display:
                clock.wait(resume)
        elif auto and display and line.startswith("[AI]"):
            # The game may finish in milliseconds. Pace its real output between cues.
            clock.wait((time.monotonic() - clock.base) * clock.speed + 0.023)
    if pending:
        raise RuntimeError("缺少预期画面：" + pending[0][0])


def run(scene, binary, clock=None):
    display = clock is not None
    rng = random.Random(scene)
    proc = subprocess.Popen(
        [str(binary), "--style", "ascii", "--seed", "1", "--no-save"],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        bufsize=0,
    )
    try:
        menu = receive(proc)
        if "Codex Naturalis v3.5.1" not in menu or "target 20" not in menu:
            raise RuntimeError("需要 v3.5.1 和默认规则")
        if display:
            clock.wait(START[scene])
            print(
                CLEAR
                + f"\033[1mLO02   /   CODEX NATURALIS      {scene + 1:02d}   {TITLES[scene]}"
                + RESET,
                flush=True,
            )
            show(menu, clock, [], True)
        for i, (at, cmd) in enumerate(zip(TIMES[scene], inputs(scene))):
            if display:
                clock.wait(at)
            send(proc, cmd, display, clock, at, rng, scene == 0 and 23 <= i <= 40)
            result = receive(proc)
            expected = EXPECT.get((scene, i), [])
            for mark in [expected] if isinstance(expected, str) else expected:
                if mark not in result:
                    raise RuntimeError(f"第 {scene + 1} 场第 {i + 1} 步缺少 {mark}")
            if display and scene == 0 and i == 23:
                print("\033[1m第 2–10 轮加速  /  同一局  /  seed 1\033[0m", flush=True)
            show(result, clock, HOLDS.get((scene, i), []), display, scene >= 2)
        if display:
            clock.wait(START[scene + 1])
    finally:
        proc.stdin.close()
        try:
            proc.wait(timeout=2)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
        proc.stdout.close()


def main():
    parser = argparse.ArgumentParser(description="Codex Naturalis 8 分 40 秒实机演示")
    parser.add_argument("--bin", type=Path, default=BIN)
    parser.add_argument("--speed", type=float, default=1)
    parser.add_argument("--scene", type=int, choices=range(1, 5))
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--now", action="store_true", help="跳过开录准备与结束等待")
    args = parser.parse_args()
    if not math.isfinite(args.speed) or args.speed <= 0:
        parser.error("倍速必须大于零")
    scenes = [args.scene - 1] if args.scene else list(range(4))
    binary = args.bin.resolve()
    for scene in scenes:
        run(scene, binary)
    if args.check:
        print(
            "通过实机预检，场次",
            [i + 1 for i in scenes],
            "，计划输入",
            sum(len(inputs(i)) for i in scenes),
            "步",
        )
        return
    active = sys.stdin.isatty() and sys.stdout.isatty()
    if active and not args.now:
        cols, rows = shutil.get_terminal_size()
        print(f"预检通过。当前 {cols} 列 × {rows} 行，建议至少 115 列 × 34 行。")
        print("空格暂停或继续，Q 退出。最后画面将保留，停止录屏后再按回车。")
        input("开始录屏后按回车，倒计时 3 秒开始：")
        for n in (3, 2, 1):
            print(CLEAR + str(n), flush=True)
            time.sleep(1)
    with keyboard(active):
        clock = Clock(args.speed, START[scenes[0]], active)
        for scene in scenes:
            run(scene, binary, clock)
        if active and not args.now:
            while os.read(0, 1) not in (b"\r", b"\n", b"q", b"Q", b""):
                pass
    print()


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\n演示已停止。")
    except (RuntimeError, ValueError, OSError) as exc:
        sys.exit(f"\n演示中止：{exc}")
