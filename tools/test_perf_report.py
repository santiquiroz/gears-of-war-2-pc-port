import json
from datetime import datetime, timedelta

import pytest

from perf_report import (
    load_run,
    main,
    parse_framestats,
    percentile,
    presentmon_summary,
    render_markdown,
    thread_summary,
)


def test_percentile_nearest_rank():
    values = [10.0, 20.0, 30.0, 40.0]
    assert percentile(values, 50) == 20.0
    assert percentile(values, 95) == 40.0
    assert percentile(values, 0) == 10.0
    with pytest.raises(ValueError):
        percentile([], 50)


def test_parse_framestats_in_window():
    start = datetime(2026, 12, 2, 17, 13, 29)
    end = start + timedelta(seconds=2)
    lines = [
        "[2026-12-02 17:13:28.000] [info] [core] [t1] FRAMESTATS frames=1 fps=60 p50_ms=10 p95_ms=20 p99_ms=30",
        "[2026-12-02 17:13:29.245] [info] [core] [t28636] FRAMESTATS frames=210 fps=41.87 p50_ms=18.507 p95_ms=45.568 p99_ms=61.495",
        "[2026-12-02 17:13:31.000] [info] [core] [t1] FRAMESTATS frames=2 fps=bad p50_ms=10 p95_ms=20 p99_ms=30",
        "[2026-12-02 17:13:30.000] [info] [core] [t1] other=message",
    ]
    result = parse_framestats(lines, start, end)
    assert len(result) == 1
    assert result[0]["frames"] == 210
    assert result[0]["fps"] == 41.87


def test_presentmon_summary():
    rows = []
    for index in range(99):
        rows.append({"Application": "gow2.exe", "FrameTime": "10", "GPUBusy": "9.5", "CPUBusy": "2"})
    rows.append({"Application": "GOW2.EXE", "FrameTime": "100", "GPUBusy": "2", "CPUBusy": "3"})
    rows.append({"Application": "notgow2.exe", "FrameTime": "1", "GPUBusy": "1", "CPUBusy": "1"})
    rows.append({"Application": "gow2.exe", "FrameTime": "NA", "GPUBusy": "1", "CPUBusy": "1"})

    summary = presentmon_summary(rows)
    assert summary is not None
    assert summary["frames"] == 100
    assert summary["p99_ms"] >= 10
    assert summary["low1_fps"] == pytest.approx(10.0)
    assert summary["avg_fps"] == pytest.approx(1000.0 / 10.9)
    assert summary["gpu_bound_pct"] == pytest.approx(99.0)


def test_presentmon_gpu_bound_half():
    rows = []
    for index in range(10):
        rows.append({
            "Application": "gow2.exe",
            "FrameTime": "10",
            "GPUBusy": "9.5" if index < 5 else "2",
            "CPUBusy": "2",
        })
    summary = presentmon_summary(rows)
    assert summary is not None
    assert summary["gpu_bound_pct"] == 50.0


def test_presentmon_26_names_skip_duplicate_presents():
    rows = [
        {"Application": "gow2.exe", "MsBetweenPresents": "13.0", "MsGPUBusy": "9", "MsCPUBusy": "13", "MsBetweenDisplayChange": "13"},
        {"Application": "gow2.exe", "MsBetweenPresents": "0.1", "MsGPUBusy": "0.05", "MsCPUBusy": "0.05", "MsBetweenDisplayChange": "NA"},
        {"Application": "gow2.exe", "MsBetweenPresents": "13.0", "MsGPUBusy": "9", "MsCPUBusy": "13", "MsBetweenDisplayChange": "40"},
        {"Application": "gow2.exe", "MsBetweenPresents": "0.1", "MsGPUBusy": "0.05", "MsCPUBusy": "0.05", "MsBetweenDisplayChange": "NA"},
    ]
    summary = presentmon_summary(rows)
    assert summary is not None
    assert summary["frames"] == 2
    assert summary["duplicate_presents"] == 2
    assert summary["avg_fps"] == pytest.approx(1000.0 / 13)
    assert summary["gpu_busy_p50"] == 9
    assert summary["display_p95_ms"] == 40


def test_presentmon_old_names_still_work():
    rows = [
        {"Application": "gow2.exe", "FrameTime": "10", "GPUBusy": "8", "CPUBusy": "3"},
        {"Application": "gow2.exe", "FrameTime": "20", "GPUBusy": "16", "CPUBusy": "5"},
    ]
    summary = presentmon_summary(rows)
    assert summary is not None
    assert summary["frames"] == 2
    assert summary["avg_fps"] == pytest.approx(1000.0 / 15)
    assert summary["gpu_busy_p50"] == 12


def test_thread_summary():
    start = datetime(2026, 12, 2, 17, 0, 0)
    end = start + timedelta(seconds=60)
    rows = [
        {"time": "2026-12-02 17:00:10", "tid": "1", "name": "Render", "cpu_ms": "10000"},
        {"time": "2026-12-02 17:00:20", "tid": "1", "name": "", "cpu_ms": "20000"},
        {"time": "2026-12-02 17:00:30", "tid": "2", "name": "Worker", "cpu_ms": "5000"},
        {"time": "2026-12-02 16:59:59", "tid": "3", "name": "Outside", "cpu_ms": "30000"},
    ]
    summary = thread_summary(rows, start, end)
    assert summary[0]["tid"] == "1"
    assert summary[0]["name"] == "Render"
    assert summary[0]["core_pct"] == 50.0
    assert summary[1]["tid"] == "2"


def test_render_markdown_missing_presentmon():
    markdown = render_markdown([
        {"name": "No PM", "presentmon": None, "framestats": [], "threads": []}
    ])
    assert "| No PM |" in markdown
    assert " - " in markdown


def test_main_end_to_end(tmp_path):
    run = tmp_path
    (run / "scenarios.json").write_text(
        json.dumps([{
            "name": "Scenario A",
            "start": "2026-12-02T17:00:00",
            "end": "2026-12-02T17:01:00",
            "presentmon_csv": None,
            "threads_csv": None,
        }]),
        encoding="utf-8",
    )
    (run / "game.log").write_text("", encoding="utf-8")
    assert main([str(run)]) == 0
    assert "Scenario A" in (run / "report.md").read_text(encoding="utf-8")


def test_main_missing_scenarios(tmp_path):
    assert main([str(tmp_path)]) == 2


def test_parse_framestats_matches_offset_window_against_local_log_stamps():
    start = datetime(2026, 12, 3, 10, 0, 0).astimezone()
    end = datetime(2026, 12, 3, 10, 1, 0).astimezone()
    lines = ["[2026-12-03 10:00:30.000] [info] [core] [t1] FRAMESTATS frames=300 fps=60.0 p50_ms=16.6 p95_ms=17.0 p99_ms=18.0 over_33_ms=0"]
    assert [r["frames"] for r in parse_framestats(lines, start, end)] == [300]
