"""Time an identical simulation interval in multiple Stellaris sessions."""
import argparse
import csv
import datetime
import os
from pathlib import Path
import re
import time


def game_log():
    if os.name == "nt":
        import winreg
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER,
                r"Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders") as key:
            root = Path(os.path.expandvars(winreg.QueryValueEx(key, "Personal")[0]))
    else:
        root = Path(os.getenv("XDG_DATA_HOME", Path.home()/".local/share"))
    return root/"Paradox Interactive/Stellaris/logs/game.log"


def sample(log, months, timeout):
    end = time.monotonic() + timeout
    markers = []
    with log.open("rb") as stream:
        stream.seek(0, 2)
        print(f"Waiting for BL_MONTH. In the console: fast_forward {(months+1)*30}", flush=True)
        pending = b""
        while len(markers) <= months:
            if time.monotonic() >= end:
                raise SystemExit("Timeout. Check Tick Monitor, game.log and the console.")
            if os.fstat(stream.fileno()).st_size < stream.tell():
                raise SystemExit("Log reset. Restart measurement.")
            chunk = stream.read()
            if not chunk:
                time.sleep(.02)
                continue
            *lines, pending = (pending + chunk).split(b"\n")
            dates = re.findall(rb"BL_MONTH (\d+)\.(\d+)\.01\b", b"\n".join(lines))
            if not dates:
                continue
            now = time.monotonic()
            year, month = map(int, dates[0])
            serial = year * 12 + month - 1
            if len(dates) != 1 or (markers and (serial != markers[-1][0]+1 or now-markers[-1][1]<.1)):
                raise SystemExit("Buffered or discontinuous markers. Discard run.")
            markers.append((serial, now))
            print(f"{year}.{month:02d}.01  {now-markers[0][1]:.2f}s", flush=True)
    return markers


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("label", choices=["baseline","delay","design","jemalloc"])
    parser.add_argument("--log", type=Path, default=game_log())
    parser.add_argument("--months", type=int, default=4)
    parser.add_argument("--timeout", type=int, default=600)
    parser.add_argument("--out", type=Path, default=Path("blp-results.csv"))
    args = parser.parse_args()
    if args.months < 1 or args.timeout < 1:
        parser.error("Use positive months and timeout")
    marks = sample(args.log, args.months, args.timeout)
    elapsed = marks[-1][1]-marks[0][1]
    rate = 30*args.months/elapsed
    with args.out.open("a", encoding="utf-8", newline="") as f:
        writer = csv.writer(f)
        if not f.tell():
            writer.writerow(["utc","variant","start_month_index","months","seconds","days_per_second"])
        writer.writerow([datetime.datetime.now(datetime.timezone.utc).isoformat(),
                         args.label,marks[0][0],args.months,round(elapsed,3),round(rate,3)])
    print(f"{rate:.3f} days/s")
