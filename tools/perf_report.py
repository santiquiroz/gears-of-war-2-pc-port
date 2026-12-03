"""Usage: python tools/perf_report.py <run_dir>"""

import csv
import json
import math
import statistics
import sys
from dataclasses import dataclass, field
from datetime import datetime, timezone
from pathlib import Path
from typing import Callable, Iterable


def percentile(values: list[float], p: float) -> float:
    if not values:
        raise ValueError("percentile requires at least one value")
    if p < 0 or p > 100:
        raise ValueError("p must be between 0 and 100")
    ordered = sorted(values)
    rank = max(1, math.ceil(p * len(ordered) / 100.0))
    return ordered[min(rank - 1, len(ordered) - 1)]


def _normal_datetime(value: datetime) -> datetime:
    # Local wall time: the game log has naive local stamps, PowerShell's 'o' format carries an offset.
    if value.tzinfo is not None:
        return value.astimezone().replace(tzinfo=None)
    return value


def _parse_iso_datetime(value: str) -> datetime | None:
    try:
        parsed = datetime.fromisoformat(value.strip().replace("Z", "+00:00"))
    except (TypeError, ValueError):
        return None
    return _normal_datetime(parsed)


def parse_framestats(
    lines: Iterable[str], start: datetime, end: datetime
) -> list[dict]:
    start = _normal_datetime(start)
    end = _normal_datetime(end)
    results: list[dict] = []
    for line in lines:
        result = _parse_framestats_line(line, start, end)
        if result is not None:
            results.append(result)
    return results


def _parse_framestats_line(
    line: str, start: datetime, end: datetime
) -> dict | None:
    if "[" not in line:
        return None
    close = line.find("]")
    if close < 0:
        return None
    timestamp = _parse_iso_datetime(line[1:close])
    if timestamp is None or timestamp < start or timestamp > end:
        return None
    if "] [info] [core]" not in line:
        return None
    if " FRAMESTATS " not in f" {line} ":
        return None
    return _parse_framestats_fields(line)


def _parse_framestats_fields(line: str) -> dict | None:
    fields: dict[str, str] = {}
    for item in line.split():
        if "=" in item:
            key, value = item.split("=", 1)
            fields[key] = value
    try:
        return {
            "frames": int(fields["frames"]),
            "fps": float(fields["fps"]),
            "p50_ms": float(fields["p50_ms"]),
            "p95_ms": float(fields["p95_ms"]),
            "p99_ms": float(fields["p99_ms"]),
        }
    except (KeyError, ValueError):
        return None


def _float_or_none(value: str | None) -> float | None:
    if value is None:
        return None
    try:
        result = float(value)
    except (TypeError, ValueError):
        return None
    return result


def _first_float(row: dict[str, str], names: list[str]) -> float | None:
    for name in names:
        result = _float_or_none(row.get(name))
        if result is not None:
            return result
    return None


DUPLICATE_PRESENT_MS = 1.0


@dataclass
class _PresentMonAccumulator:
    frame_times: list[float] = field(default_factory=list)
    gpu_busy: list[float] = field(default_factory=list)
    cpu_busy: list[float] = field(default_factory=list)
    display_times: list[float] = field(default_factory=list)
    duplicate_presents: int = 0
    gpu_bound_count: int = 0
    gpu_bound_total: int = 0


def _add_presentmon_gpu(acc: _PresentMonAccumulator, row: dict[str, str], frame_time: float) -> None:
    gpu = _first_float(row, ["GPUBusy", "MsGPUBusy"])
    if gpu is None:
        return
    acc.gpu_busy.append(gpu)
    acc.gpu_bound_total += 1
    if gpu >= 0.85 * frame_time:
        acc.gpu_bound_count += 1


def _add_presentmon_row(acc: _PresentMonAccumulator, row: dict[str, str]) -> None:
    application = row.get("Application", "")
    if application.lower() != "gow2.exe":
        return
    frame_time = _first_float(row, ["FrameTime", "MsBetweenPresents"])
    if frame_time is None:
        return
    if frame_time < DUPLICATE_PRESENT_MS:
        acc.duplicate_presents += 1
        return
    acc.frame_times.append(frame_time)
    _add_presentmon_gpu(acc, row, frame_time)

    cpu = _first_float(row, ["CPUBusy", "MsCPUBusy"])
    if cpu is not None:
        acc.cpu_busy.append(cpu)

    display = _first_float(row, ["DisplayedTime", "MsBetweenDisplayChange"])
    if display is not None:
        acc.display_times.append(display)


def _presentmon_duplicate_result(acc: _PresentMonAccumulator) -> dict:
    return {
        "frames": 0,
        "duplicate_presents": acc.duplicate_presents,
        "avg_fps": None,
        "p50_ms": None,
        "p95_ms": None,
        "p99_ms": None,
        "low1_fps": None,
        "gpu_busy_p50": None,
        "gpu_busy_p95": None,
        "cpu_busy_p50": None,
        "gpu_bound_pct": None,
        "display_p95_ms": (
            percentile(acc.display_times, 95) if acc.display_times else None
        ),
    }


def _presentmon_full_result(acc: _PresentMonAccumulator) -> dict:
    worst_count = max(1, math.ceil(len(acc.frame_times) * 0.01))
    worst_times = sorted(acc.frame_times)[-worst_count:]
    return {
        "frames": len(acc.frame_times),
        "duplicate_presents": acc.duplicate_presents,
        "avg_fps": 1000.0 / statistics.mean(acc.frame_times),
        "p50_ms": percentile(acc.frame_times, 50),
        "p95_ms": percentile(acc.frame_times, 95),
        "p99_ms": percentile(acc.frame_times, 99),
        "low1_fps": 1000.0 / statistics.mean(worst_times),
        "gpu_busy_p50": statistics.median(acc.gpu_busy) if acc.gpu_busy else None,
        "gpu_busy_p95": percentile(acc.gpu_busy, 95) if acc.gpu_busy else None,
        "cpu_busy_p50": statistics.median(acc.cpu_busy) if acc.cpu_busy else None,
        "display_p95_ms": (
            percentile(acc.display_times, 95) if acc.display_times else None
        ),
        "gpu_bound_pct": (
            100.0 * acc.gpu_bound_count / acc.gpu_bound_total
            if acc.gpu_bound_total
            else None
        ),
    }


def presentmon_summary(rows: list[dict[str, str]]) -> dict | None:
    acc = _PresentMonAccumulator()
    for row in rows:
        _add_presentmon_row(acc, row)
    if not acc.frame_times:
        if acc.duplicate_presents == 0:
            return None
        return _presentmon_duplicate_result(acc)
    return _presentmon_full_result(acc)


def thread_summary(
    rows: list[dict[str, str]],
    start: datetime,
    end: datetime,
    top: int = 5,
) -> list[dict]:
    start = _normal_datetime(start)
    end = _normal_datetime(end)
    totals, names = _accumulate_thread_cpu(rows, start, end)
    window_ms = (end - start).total_seconds() * 1000.0
    threads = []
    for tid, cpu_ms in totals.items():
        core_pct = 100.0 * cpu_ms / window_ms if window_ms > 0 else 0.0
        threads.append(
            {
                "tid": tid,
                "name": names.get(tid, f"tid {tid}"),
                "core_pct": core_pct,
            }
        )
    threads.sort(key=lambda item: item["core_pct"], reverse=True)
    return threads[: max(0, top)]


def _accumulate_thread_cpu(
    rows: list[dict[str, str]], start: datetime, end: datetime
) -> tuple[dict[str, float], dict[str, str]]:
    totals: dict[str, float] = {}
    names: dict[str, str] = {}
    for row in rows:
        timestamp = _parse_iso_datetime(row.get("time", ""))
        if timestamp is None or timestamp < start or timestamp > end:
            continue
        tid = str(row.get("tid", "")).strip()
        if not tid:
            continue
        cpu_ms = _float_or_none(row.get("cpu_ms"))
        if cpu_ms is None:
            continue
        totals[tid] = totals.get(tid, 0.0) + cpu_ms
        name = str(row.get("name", "")).strip()
        if name:
            names[tid] = name
    return totals, names


def _one_decimal(value: float) -> str:
    return f"{value:.1f}"


def _two_decimals(value: float) -> str:
    return f"{value:.2f}"


_PRESENTMON_FORMATTERS: tuple[tuple[str, Callable[[object], str]], ...] = (
    ("avg_fps", _one_decimal),
    ("low1_fps", _one_decimal),
    ("p50_ms", _two_decimals),
    ("p95_ms", _two_decimals),
    ("p99_ms", _two_decimals),
    ("gpu_busy_p50", _two_decimals),
    ("gpu_bound_pct", _one_decimal),
    ("cpu_busy_p50", _two_decimals),
    ("duplicate_presents", str),
    ("display_p95_ms", _two_decimals),
)


def _format_or_dash(
    value: float | int | str | None,
    formatter: Callable[[object], str],
) -> str:
    if value is None:
        return "-"
    return formatter(value)


def _presentmon_cells(presentmon: dict | None) -> list[str]:
    if presentmon is None:
        return ["-" for _ in _PRESENTMON_FORMATTERS]
    return [
        _format_or_dash(presentmon.get(key), formatter)
        for key, formatter in _PRESENTMON_FORMATTERS
    ]


def _game_fps_cell(framestats: list[dict]) -> str:
    if not framestats:
        return "-"
    return _one_decimal(
        statistics.mean(float(item["fps"]) for item in framestats)
    )


def _thread_lines(results: list[dict]) -> list[str]:
    lines: list[str] = []
    for result in results:
        threads = result.get("threads", [])
        if threads:
            thread_text = ", ".join(
                f"{thread['name']} {_one_decimal(thread['core_pct'])}%"
                for thread in threads
            )
            lines.append(f"**{result['name']}** top threads: {thread_text}")
    return lines


def render_markdown(results: list[dict]) -> str:
    lines = [
        "| scenario | avg fps | 1% low | p50 ms | p95 ms | p99 ms | "
        "GPU busy p50 | GPU-bound % | CPU busy p50 | "
        "dup presents | display p95 ms | "
        "game fps (FRAMESTATS mean) |",
        "|---|---:|---:|---:|---:|---:|---:|---:|---:|"
        "---:|---:|---:|",
    ]

    for result in results:
        presentmon = result.get("presentmon")
        framestats = result.get("framestats", [])
        pm_values = _presentmon_cells(presentmon)
        game_fps = _game_fps_cell(framestats)
        cells = [str(result["name"]), *pm_values, game_fps]
        lines.append("| " + " | ".join(cells) + " |")
    lines.extend(_thread_lines(results))
    return "\n".join(lines) + "\n"


def _read_csv_rows(path: Path) -> list[dict[str, str]]:
    if not path.is_file():
        return []
    with path.open("r", encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def load_run(run_dir: Path) -> list[dict]:
    run_dir = Path(run_dir)
    scenarios_path = run_dir / "scenarios.json"
    with scenarios_path.open("r", encoding="utf-8") as handle:
        scenarios = json.load(handle)

    log_path = run_dir / "game.log"
    if log_path.is_file():
        log_lines = log_path.read_text(encoding="utf-8").splitlines()
    else:
        log_lines = []

    results = []
    for scenario in scenarios:
        start = _parse_iso_datetime(str(scenario["start"]))
        end = _parse_iso_datetime(str(scenario["end"]))
        if start is None or end is None:
            continue

        presentmon_path = scenario.get("presentmon_csv")
        presentmon_rows = (
            _read_csv_rows(run_dir / presentmon_path)
            if presentmon_path
            else []
        )
        threads_path = scenario.get("threads_csv")
        thread_rows = (
            _read_csv_rows(run_dir / threads_path)
            if threads_path
            else []
        )

        results.append(
            {
                "name": scenario["name"],
                "presentmon": presentmon_summary(presentmon_rows),
                "framestats": parse_framestats(log_lines, start, end),
                "threads": thread_summary(thread_rows, start, end),
            }
        )
    return results


def main(argv: list[str] | None = None) -> int:
    args = sys.argv[1:] if argv is None else argv
    if len(args) != 1:
        print("usage: python tools/perf_report.py <run_dir>", file=sys.stderr)
        return 2

    run_dir = Path(args[0])
    scenarios_path = run_dir / "scenarios.json"
    if not scenarios_path.is_file():
        print(f"missing scenarios.json: {scenarios_path}", file=sys.stderr)
        return 2

    markdown = render_markdown(load_run(run_dir))
    print(markdown, end="")
    (run_dir / "report.md").write_text(markdown, encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
