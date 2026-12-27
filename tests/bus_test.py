"""Plays over a hub of its own on a VT without a screen, and saves what the VT shows.

    python bus_test.py <Balatologato.exe> <game_test.exe> <can-tcp-hub.exe> <HeadlessVT.exe of AgIsoKrumpliulteto> <output folder>
"""
import pathlib
import re
import struct
import subprocess
import sys
import time

game, game_test, hub, headless_vt, out = (str(pathlib.Path(a).resolve()) for a in sys.argv[1:6])
levels = str(pathlib.Path(__file__).resolve().parents[1] / "levels.txt")
out = pathlib.Path(out)
out.mkdir(parents=True, exist_ok=True)
ADDRESS = "127.0.0.1:31600"
solutions = re.findall(r"level \d+, \d+ steps: (\d+)", subprocess.run([game_test, levels], capture_output=True, text=True).stdout)
processes, failures, told = [], 0, 0


def start(name, *command):
    processes.append(subprocess.Popen(command, cwd=out, stdin=subprocess.PIPE, stdout=open(out / name, "wb"), stderr=subprocess.STDOUT, bufsize=0))
    return processes[-1]


def check(name, good, detail=""):
    global failures
    failures += not good
    print("OK    " if good else "FAILED", name, detail, flush=True)


def log(name="vt.log"):
    return (out / name).read_text("latin-1")


def tell(*lines):
    global told
    told += 1
    vt.stdin.write(("\n".join(lines) + "\nmask\n").encode())
    deadline = time.time() + 60
    while log().count("mask ") < told and time.time() < deadline:
        time.sleep(0.02)


def value(object_id):
    tell("get %d" % object_id)
    return int(re.findall(r"^%d = (\d+)" % object_id, log(), re.M)[-1])


def pointers(name):
    """What the pointers hold in the dumped pool: the map, the banner, and the cells that are not empty"""
    tell("wait 300", "dump " + name)
    data = (out / name).read_bytes()

    def pointer(i):
        return struct.unpack_from("<H", data, data.index(struct.pack("<HB", i, 27)) + 3)[0]
    return pointer(3000), pointer(3003), sorted(v for v in map(pointer, range(4000, 4132)) if v != 0xFFFF)


try:
    start("hub.log", hub, "--listen", ADDRESS, "--ports", "1", "--web", "0", "--no-browser", "--no-isoaglib", "--settings", str(out / "hub.ini"))
    time.sleep(1.5)
    vt = start("vt.log", headless_vt, ADDRESS)
    program = start("game.log", game, "--interface", ADDRESS, "--levels", levels)
    vt.stdin.write(b"wait 3000\n")
    for _ in range(25):
        tell("wait 1000")
        if "connected" in log("game.log"):
            break
    check("the VT took the pool", "pool parsed: ok" in log() and "connected" in log("game.log"))
    check("the first level is shown", pointers("start.iop") == (7000, 0xFFFF, [6000, 6004, 6004]))
    tell("hold 1 1000", "wait 300")
    check("a held key repeats", value(3002) >= 2, value(3002))
    tell("press 6", "wait 300")
    check("restart", value(3002) == 0)
    tell("press 2", "press 5", "wait 300")
    check("undo", value(3002) == 0)
    for i in (0, 1):
        # Every 50 ms, faster than anybody plays
        tell(*["press " + step for step in solutions[i][:-1]])
        check("level %d is not done before the last step" % (i + 1), pointers("level%d_play.iop" % (i + 1))[1] == 0xFFFF)
        tell("press " + solutions[i][-1])
        level_map, banner, cells = pointers("level%d_done.iop" % (i + 1))
        check("level %d is done" % (i + 1), level_map == 7000 + i and banner == 6009 and set(cells[1:]) == {6005} and value(3002) == len(solutions[i]), cells)
        tell("press 7", "wait 300")
        check("the next level", value(3001) == i + 2 and value(3002) == 0)
    for i in range(2, len(solutions)):
        pointers("level%d.iop" % (i + 1))
        tell("press 7", "wait 300")
    check("after the last level comes the first", value(3001) == 1)
    check("no warnings, still running", program.poll() is None and "[stack]" not in log("game.log"), log("game.log")[-300:])
finally:
    for process in processes:
        process.kill()
raise SystemExit(1 if failures else 0)
