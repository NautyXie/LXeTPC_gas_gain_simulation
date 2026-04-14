import argparse
import json
import os
import shlex
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import asdict, dataclass
from datetime import datetime
from pathlib import Path
from time import perf_counter


@dataclass
class SimulationTask:
    height: int
    pressure: float
    temperature: float
    events: int


@dataclass
class TaskResult:
    height: int
    attempts: int
    returncode: int
    duration_sec: float
    command: str
    stderr_tail: str


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Run Garfield++ simulations with configurable scheduling and preflight checks."
    )
    parser.add_argument("--height-min", type=int, default=-10)
    parser.add_argument("--height-max", type=int, default=50)
    parser.add_argument("--height-step", type=int, default=1)
    parser.add_argument("--pressure", type=float, default=1.6)
    parser.add_argument("--temperature", type=float, default=172.0)
    parser.add_argument("--events", type=int, default=100000)
    parser.add_argument("--max-workers", type=int, default=None)
    parser.add_argument("--retries", type=int, default=1)
    parser.add_argument("--executable", type=Path, default=Path("build/main"))
    parser.add_argument("--output-root", type=Path, default=Path("output"))
    parser.add_argument("--log-dir", type=Path, default=Path("logs"))
    parser.add_argument(
        "--root-script",
        type=Path,
        default=Path("/home/xlf/frameworks/root_6_30/install/bin/thisroot.sh"),
        help="Optional ROOT setup script. If omitted, environment is expected to be pre-configured.",
    )
    parser.add_argument(
        "--garfield-script",
        type=Path,
        default=Path("/home/xlf/frameworks/garfieldpp/install/share/Garfield/setupGarfield.sh"),
        help="Optional Garfield++ setup script. If omitted, environment is expected to be pre-configured.",
    )
    parser.add_argument(
        "--check-only",
        action="store_true",
        help="Run preflight checks only, without launching simulations.",
    )
    return parser.parse_args()


def build_tasks(args: argparse.Namespace) -> list[SimulationTask]:
    if args.height_step == 0:
        raise ValueError("height-step cannot be zero")

    step = args.height_step
    if args.height_min > args.height_max and step > 0:
        step = -step
    if args.height_min < args.height_max and step < 0:
        step = -step

    heights = list(range(args.height_min, args.height_max + (1 if step > 0 else -1), step))
    if not heights:
        raise ValueError("No scan points were generated. Check height range and step.")
    if args.events <= 0:
        raise ValueError("events must be > 0")

    return [
        SimulationTask(
            height=h,
            pressure=args.pressure,
            temperature=args.temperature,
            events=args.events,
        )
        for h in heights
    ]


def tail_lines(text: str, n_lines: int = 20) -> str:
    lines = text.strip().splitlines()
    if not lines:
        return ""
    return "\n".join(lines[-n_lines:])


def missing_input_files(project_root: Path, heights: list[int]) -> list[str]:
    missing: list[str] = []
    for h in heights:
        mesh = project_root / "input" / "mesh" / f"mesh_hL_{h}.mphtxt"
        field = project_root / "input" / "field" / f"field_hL_{h}.txt"
        if not mesh.exists():
            missing.append(str(mesh))
        if not field.exists():
            missing.append(str(field))
    return missing


def preflight(args: argparse.Namespace, tasks: list[SimulationTask], project_root: Path) -> None:
    exe_path = (project_root / args.executable).resolve()
    if not exe_path.exists():
        raise FileNotFoundError(f"Executable not found: {exe_path}")
    if not os.access(exe_path, os.X_OK):
        raise PermissionError(f"Executable is not runnable: {exe_path}")

    missing = missing_input_files(project_root, [task.height for task in tasks])
    if missing:
        preview = "\n".join(missing[:10])
        raise FileNotFoundError(
            f"Input files are missing for the scan grid. First 10 missing paths:\n{preview}"
        )

    for script in (args.root_script, args.garfield_script):
        if script and not script.exists():
            raise FileNotFoundError(f"Setup script not found: {script}")

    (project_root / args.output_root).mkdir(parents=True, exist_ok=True)
    (project_root / args.log_dir).mkdir(parents=True, exist_ok=True)


def run_task(
    task: SimulationTask,
    args: argparse.Namespace,
    project_root: Path,
) -> TaskResult:
    exe_path = (project_root / args.executable).resolve()
    cmd = [
        str(exe_path),
        str(task.height),
        str(task.pressure),
        str(task.temperature),
        str(task.events),
        str((project_root / args.output_root).resolve()),
    ]

    command_str = " ".join(shlex.quote(token) for token in cmd)
    setup_cmds = []
    if args.root_script:
        setup_cmds.append(f"source {shlex.quote(str(args.root_script))}")
    if args.garfield_script:
        setup_cmds.append(f"source {shlex.quote(str(args.garfield_script))}")

    attempts = 0
    start = perf_counter()
    completed = None
    for attempt in range(args.retries + 1):
        attempts = attempt + 1
        if setup_cmds:
            full_cmd = " && ".join(setup_cmds + [command_str])
            completed = subprocess.run(
                ["/bin/bash", "-lc", full_cmd],
                cwd=project_root,
                capture_output=True,
                text=True,
            )
        else:
            completed = subprocess.run(
                cmd,
                cwd=project_root,
                capture_output=True,
                text=True,
            )
        if completed.returncode == 0:
            break

    duration = perf_counter() - start
    return TaskResult(
        height=task.height,
        attempts=attempts,
        returncode=completed.returncode if completed else 1,
        duration_sec=duration,
        command=command_str,
        stderr_tail=tail_lines((completed.stderr if completed else "")),
    )


def write_summary(
    args: argparse.Namespace,
    tasks: list[SimulationTask],
    results: list[TaskResult],
    project_root: Path,
) -> Path:
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    summary_path = (project_root / args.log_dir / f"run_summary_{timestamp}.json").resolve()
    payload = {
        "generated_at": timestamp,
        "config": {
            "height_min": args.height_min,
            "height_max": args.height_max,
            "height_step": args.height_step,
            "pressure": args.pressure,
            "temperature": args.temperature,
            "events": args.events,
            "max_workers": args.max_workers,
            "retries": args.retries,
            "executable": str(args.executable),
            "output_root": str(args.output_root),
        },
        "task_count": len(tasks),
        "results": [asdict(r) for r in sorted(results, key=lambda item: item.height)],
    }
    summary_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")
    return summary_path


def main() -> int:
    args = parse_args()
    project_root = Path(__file__).resolve().parent
    tasks = build_tasks(args)
    preflight(args, tasks, project_root)

    print(f"Preflight check passed. Task count: {len(tasks)}")
    if args.check_only:
        print("Check-only mode enabled, no simulations launched.")
        return 0

    max_workers = args.max_workers or min(len(tasks), os.cpu_count() or 1)
    if max_workers <= 0:
        max_workers = 1
    print(f"Using max_workers={max_workers}")

    results: list[TaskResult] = []
    with ThreadPoolExecutor(max_workers=max_workers) as executor:
        future_map = {
            executor.submit(run_task, task, args, project_root): task
            for task in tasks
        }
        done_count = 0
        for future in as_completed(future_map):
            task = future_map[future]
            result = future.result()
            results.append(result)
            done_count += 1
            status = "OK" if result.returncode == 0 else "FAIL"
            print(
                f"[{done_count}/{len(tasks)}] hL={task.height:>4} status={status} "
                f"attempts={result.attempts} duration={result.duration_sec:.2f}s"
            )

    failed = [r for r in results if r.returncode != 0]
    summary_path = write_summary(args, tasks, results, project_root)
    print(f"Summary written to {summary_path}")

    if failed:
        print(f"Failed tasks: {len(failed)}")
        for item in sorted(failed, key=lambda x: x.height)[:10]:
            print(f"hL={item.height}: rc={item.returncode}, stderr tail:\n{item.stderr_tail}")
        return 1

    print("All tasks completed successfully.")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"Fatal error: {exc}", file=sys.stderr)
        raise SystemExit(2)