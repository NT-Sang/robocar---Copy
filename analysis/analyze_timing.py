#!/usr/bin/env python3
"""Validate RoboCar timing CSV and summarize response-time samples."""

import argparse
import csv
import math
import statistics
import sys
from pathlib import Path

REQUIRED_COLUMNS = {
    "run_id",
    "timestamp_us",
    "task",
    "event",
    "release_us",
    "start_us",
    "finish_us",
    "deadline_us",
    "miss",
}


def percentile_nearest_rank(values: list[int], percentile: float) -> int:
    ordered = sorted(values)
    return ordered[max(0, math.ceil(percentile * len(ordered)) - 1)]


def analyze(path: Path) -> int:
    with path.open(newline="", encoding="utf-8-sig") as source:
        reader = csv.DictReader(source)
        if reader.fieldnames is None:
            raise ValueError("CSV has no header")

        missing = REQUIRED_COLUMNS.difference(reader.fieldnames)
        if missing:
            raise ValueError(f"CSV is missing columns: {', '.join(sorted(missing))}")

        rows = []
        previous_timestamps = {}
        for line_number, row in enumerate(reader, start=2):
            try:
                timestamp = int(row["timestamp_us"])
                release = int(row["release_us"])
                start = int(row["start_us"])
                finish = int(row["finish_us"])
                deadline = int(row["deadline_us"])
                miss = int(row["miss"])
            except (TypeError, ValueError) as error:
                raise ValueError(f"line {line_number}: invalid numeric field") from error

            previous_timestamp = previous_timestamps.get(row["task"], -1)
            if timestamp < previous_timestamp:
                raise ValueError(
                    f"line {line_number}: timestamps for {row['task']} are not monotonic"
                )
            if not (finish >= start >= release):
                raise ValueError(f"line {line_number}: expected finish >= start >= release")
            if miss not in (0, 1) or miss != int(finish > deadline):
                raise ValueError(f"line {line_number}: miss does not match finish/deadline")

            previous_timestamps[row["task"]] = timestamp
            rows.append((row["task"], finish - release, miss))

    if not rows:
        raise ValueError("CSV contains no timing records")

    print(f"records={len(rows)}")
    for task in sorted({record[0] for record in rows}):
        response_times = [response for name, response, _ in rows if name == task]
        misses = sum(miss for name, _, miss in rows if name == task)
        print(
            f"{task}: n={len(response_times)}, misses={misses}, "
            f"min={min(response_times)}, mean={statistics.mean(response_times):.2f}, "
            f"median={statistics.median(response_times):.2f}, "
            f"P95={percentile_nearest_rank(response_times, 0.95)}, "
            f"P99={percentile_nearest_rank(response_times, 0.99)}, "
            f"max={max(response_times)}, stddev={statistics.pstdev(response_times):.2f} us"
        )
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv_file", type=Path, help="CSV file exported from LoggerTask")
    args = parser.parse_args()
    try:
        return analyze(args.csv_file)
    except (OSError, ValueError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
