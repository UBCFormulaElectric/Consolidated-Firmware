"""
update.py
-----------------
Main driver script used to update code over the CAN bus.

"""

import argparse
import os
from typing import List, Optional

import can
import intelhex
from rich.console import Console, Group
from rich.live import Live
from rich.progress import Progress, TextColumn, BarColumn, DownloadColumn
from rich.progress import TaskID
from typing import Callable

import boards
import bootloader
import can_router
import drop_watcher
from concurrent.futures import ThreadPoolExecutor, as_completed

console = Console()
status = console.status("Status")
progress = Progress(
    TextColumn("[progress.description]{task.description}"),
    BarColumn(),
    DownloadColumn(),
)

MAX_UPDATE_ATTEMPTS = 3 # first attempt + 2 retries

def all_goto_bootloader(live: Live, bootloaders: List[bootloader.Bootloader]) -> List[boards.Board]:
    """
    Put every board into bootloader mode. Tries every board even if one fails.

    :return: Boards that did not enter bootloader mode.
    """
    live.console.log("Putting all boards into bootloader mode")
    bootload_task = progress.add_task("Jump to Bootloader")
    failed: List[boards.Board] = []
    first_boards = [b for b in bootloaders if b.board.power_cycles_others]
    last_boards = [b for b in bootloaders if not b.board.power_cycles_others]
    bootloaders = first_boards + last_boards
    for b_idx, bootload_board in enumerate(bootloaders):
        progress.update(
            task_id=bootload_task,
            total=len(bootloaders),
            completed=b_idx,
            description=f"Putting {bootload_board.board.name} into bootloader mode",
        )
        if not bootload_board.goto_bootloader(retry=True):
            failed.append(bootload_board.board)
            live.console.log(f"[red]{bootload_board.board.name} did not enter bootloader mode")
    progress.remove_task(bootload_task)
    if not failed:
        live.console.log(f"[bold green]All boards pushed into bootloader mode successfully")
    return failed


def all_goto_app(live: Live, bootloaders: List[bootloader.Bootloader]) -> List[boards.Board]:
    """
    Send every board to its app. Tries every board even if one fails.

    :return: Boards that did not start their app.
    """
    live.console.log("Pushing all boards out of bootloader mode")
    app_task = progress.add_task("Jump to App")
    failed: List[boards.Board] = []
    first_boards = [b for b in bootloaders if not b.board.power_cycles_others]
    last_boards = [b for b in bootloaders if b.board.power_cycles_others]
    bootloaders = first_boards + last_boards
    for b_idx, bootload_board in enumerate(bootloaders):
        progress.update(
            task_id=app_task,
            total=len(bootloaders),
            completed=b_idx,
            description=f"Putting {bootload_board.board.name} into application mode",
        )
        if not bootload_board.goto_app(retry=True):
            failed.append(bootload_board.board)
            live.console.log(f"[red]{bootload_board.board.name} did not start its app")
    progress.remove_task(app_task)
    if not failed:
        live.console.log(
            f"[bold green]All boards pushed out of bootloader mode successfully"
        )
    return failed

def update_with_retries(session: bootloader.Bootloader, live: Live) -> None:
    """
    Run one board's update, retrying on failure. Raises the last error if every reattempt fails. 
    """
    for attempt in range(1, MAX_UPDATE_ATTEMPTS + 1):
        session.clear_rx_queue()
        try:
            # A board's bootloader can reset and fall back to its app, which ignores bootloader commands.
            # Push it back into bootloader mode before retrying (also clears a stuck update state).
            if attempt > 1 and not session.goto_bootloader(retry=True):
                raise TimeoutError(f"Bootloader for {session.board.name} did not re-enter bootloader mode")
            session.update()
            return
        except bootloader.PowerCycledError:
            # Don't retry: this board was just power cycled, and retrying the VC would send GO_TO_BOOT
            # to its app, resetting it and power cycling everyone again.
            raise
        except (RuntimeError, TimeoutError, can.CanError) as e:
            live.console.log(f"[yellow]{session.board.name} attempt {attempt}/{MAX_UPDATE_ATTEMPTS} failed: {e}")
            if attempt == MAX_UPDATE_ATTEMPTS:
                raise

def make_ui_callback(task_id: TaskID, board_name:str) -> Callable[[str, int, int], None]:
    def callback(description, total, completed):
        progress.update(task_id=task_id, description=f"{board_name}: {description}", total=total, completed=completed)
    return callback



def update(
    bus: can.Bus, configs: List[boards.Board], build_dir: str, is_fd: bool, only: bool, router: can_router.CanRouter,
    watcher: drop_watcher.PowerCyclerDropWatcher, max_workers: Optional[int] = None,
) -> None:
    """Update and handle UI."""
    num_boards = len(configs)
    board_tasks = {board: progress.add_task(board.name, total=None) for board in configs}
    bootloaders: List[bootloader.Bootloader] = [
        bootloader.Bootloader(
            bus=bus,
            board=board,
            ui_callback=make_ui_callback(board_tasks[board], board.name),
            ih=intelhex.IntelHex(os.path.join(build_dir, board.path)),
            is_fd=is_fd,
            rx_queue=router.queue_for(board),
            power_cycled=watcher.dropped,
        )
        for board in configs
    ]

    boards_to_bootload = configs if only else boards.hexray_boards

    hexray_bootloaders = [
        bootloader.Bootloader(
            bus=bus,
            board=board,
            ui_callback=lambda *args: None, # *args accepts any num of args and lambda ignores all
            ih=intelhex.IntelHex(os.path.join(build_dir, board.path)),
            is_fd=is_fd,
            rx_queue=router.queue_for(board),
            power_cycled=watcher.dropped,
        )
        for board in boards_to_bootload
    ]

    with Live(Group(status, progress), transient=True) as live:
        # Boards that never reached bootloader mode are skipped: they aren't flashed or sent to app.
        not_in_bootloader = all_goto_bootloader(live, hexray_bootloaders)

        # Watch the boards that power the others (VC) only once they're confirmed in bootloader, so their
        # app traffic from before GO_TO_BOOT isn't mistaken for a drop.
        watcher.arm(
            session.board
            for session in hexray_bootloaders
            if session.board.power_cycles_others and session.board not in not_in_bootloader
        )

        flash_sessions = [session for session in bootloaders if session.board not in not_in_bootloader]
        for board in configs:
            if board in not_in_bootloader:
                progress.update(board_tasks[board], description=f"[red]{board.name}: skipped, not in bootloader")

        live.console.log(
            f"Updating firmware for boards: [blue bold]{', '.join(session.board.name for session in flash_sessions)}"
        )
        failed_boards = []
        # Flash every board in parallel, one worker thread per board. This is safe because each
        # session only receives from its own queue (see can_router.py) and the bus is a ThreadSafeBus.
        # Leaving the with block waits for every board to finish.
        # max_workers caps how many boards program at once, to limit bus load. Default: all of them.
        with ThreadPoolExecutor(max_workers=max_workers or max(len(flash_sessions), 1)) as pool:
            status.update(f"Updating {len(flash_sessions)} boards in parallel")
            # submit() starts each board's update() on a worker and returns a Future for its result.
            # Map each Future back to its session so we know which board finished.
            futures = {pool.submit(update_with_retries, bootload_board, live): bootload_board for bootload_board in flash_sessions}
            # as_completed() yields each Future as its board finishes, in whatever order that happens.
            for future in as_completed(futures):
                bootload_board = futures[future]
                task_id = board_tasks[bootload_board.board]
                # Re-raises any exception from that board's update() here on the main thread.
                # Boards already running keep going until they finish. Collect boards that failed every attempt which stay in bootloader.
                # The rest go to their app code.
                try:
                    future.result()
                    live.console.log(f"[green]{bootload_board.board.name} updated successfully")
                    progress.update(task_id, description=f"[green]{bootload_board.board.name}: done")
                except bootloader.PowerCycledError as e:
                    failed_boards.append(bootload_board.board)
                    live.console.log(f"[red]{e}")
                    progress.update(task_id, description=f"[red]{bootload_board.board.name}: power cycled")
                except (RuntimeError, TimeoutError, can.CanError) as e:
                    failed_boards.append(bootload_board.board)
                    live.console.log(f"[red]{bootload_board.board.name} failed after {MAX_UPDATE_ATTEMPTS} attempts: {e}")
                    progress.update(task_id, description=f"[red]{bootload_board.board.name}: failed")
        # Stop watching before deciding who goes to app: the VC's app starting is expected from here on.
        watcher.disarm()
        dropped_board = watcher.dropped_board if watcher.dropped.is_set() else None
        for task_id in board_tasks.values():
            progress.remove_task(task_id)
        skipped_boards = [board for board in configs if board in not_in_bootloader]
        if not failed_boards and not skipped_boards and dropped_board is None:
            live.console.log(
                f"[bold green]Firmware update successfully ({num_boards} board{'s' if num_boards > 1 else ''} updated)"
            )

        if dropped_board is not None:
            # The VC is already running its app and everything it powers was just power cycled, so there is
            # nothing to hold and nobody to send to app: boards that finished are already in their new app,
            # boards that didn't are wherever their bootloader left them (old app if it was still valid).
            live.console.log(f"[bold red]{dropped_board.name} dropped into its app mid-flash, skipping jump to app")
            held_boards: List[boards.Board] = []
            app_failed_boards: List[boards.Board] = []
        else:
            # If any board we meant to flash failed or never entered bootloader, keep the boards that power cycle
            # others (VC) in bootloader. Their app turns the efuses off on startup, which would power cycle the
            # failed boards out of bootloader and into old/mismatched app code.
            update_had_failure = bool(failed_boards or skipped_boards)
            held_boards = [
                session.board
                for session in hexray_bootloaders
                if update_had_failure
                and session.board.power_cycles_others
                and session.board not in failed_boards
                and session.board not in not_in_bootloader
            ]
            app_sessions = [
                session
                for session in hexray_bootloaders
                if session.board not in failed_boards
                and session.board not in not_in_bootloader
                and session.board not in held_boards
            ]
            app_failed_boards = all_goto_app(live, app_sessions)

        # Report every problem together at the end, so one board can't hide another.
        problems = []
        if dropped_board is not None:
            problems.append(
                f"{dropped_board.name} dropped out of its bootloader into its app mid-flash, which power cycled "
                f"every board it powers (check the {dropped_board.name} for a reset reason)"
            )
        if skipped_boards:
            problems.append(f"not updated, never entered bootloader: {', '.join(b.name for b in skipped_boards)}")
        if failed_boards and dropped_board is not None:
            # After the power cycle these are in their old app if it was still valid, or in bootloader if not.
            problems.append(f"update did not finish before the power cycle: {', '.join(b.name for b in failed_boards)}")
        elif failed_boards:
            problems.append(f"update failed, still in bootloader: {', '.join(b.name for b in failed_boards)}")
        if held_boards:
            problems.append(
                f"held in bootloader so their efuses stay on and the failed boards stay in bootloader: "
                f"{', '.join(b.name for b in held_boards)}"
            )
        if app_failed_boards:
            problems.append(f"did not start their app: {', '.join(b.name for b in app_failed_boards)}")
        if problems:
            message = "; ".join(problems) + ". Rerun CANup to retry these boards."
            if held_boards:
                message += (
                    f" DO NOT power cycle the car before rerunning: a power cycle sends "
                    f"{', '.join(b.name for b in held_boards)} to its app, which turns the efuses off and boots "
                    f"the failed boards into their old app code."
                )
            raise RuntimeError(message)


def erase(bus: can.Bus, configs: List[boards.Board], is_fd: bool, router: can_router.CanRouter) -> None:
    """Erase and handle UI."""
    # push all boards into bootloader
    num_boards = len(configs)
    steps_task = progress.add_task("Steps")
    bootloaders = [
        bootloader.Bootloader(
            bus=bus,
            board=board,
            ui_callback=lambda description, total, completed: progress.update(
                task_id=steps_task,
                total=total,
                description=description,
                completed=completed,
            ),
            is_fd=is_fd,
            rx_queue=router.queue_for(board)
        )
        for board in configs
    ]

    with Live(Group(status, progress), transient=True) as live:
        not_in_bootloader = all_goto_bootloader(live, bootloaders)
        if not_in_bootloader:
            raise TimeoutError(
                f"Failed to put {', '.join(b.name for b in not_in_bootloader)} into bootloader mode"
            )

        live.console.log(
            f"Erasing with config: [blue bold]{', '.join(board.name for board in configs)}"
        )
        for b_idx, bootloader_board in enumerate(bootloaders):
            # TODO do this in parallel
            status.update(f"Sending board {bootloader_board.board.name} to bootloader")
            status.update(
                f"Erasing board [yellow]{b_idx + 1}/{num_boards}[/]: [blue bold]{bootloader_board.board.name}"
            )
            bootloader_board.erase()
            live.console.log(
                f"[green]{bootloader_board.board.name} erased successfully"
            )
        progress.remove_task(steps_task)
        live.console.log(
            f"[bold green]Erase successful ({num_boards} board{'s' if num_boards > 1 else ''} erased)"
        )


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--bus", type=str, default="vector", help="python-can bus type")
    parser.add_argument("--channel", type=str, default="0", help="python-can channel")
    parser.add_argument(
        "--bit_rate", type=int, default=1000000, help="CAN bus bit rate"
    )
    parser.add_argument(
        "--config",
        "-c",
        type=str,
        required=True,
        help="Config to load. Note that you can specify multiple with comma separation.",
    )
    parser.add_argument(
        "--build",
        "-b",
        type=str,
        help="Path to Consolidated-Firmware firmware build directory (build_fw_deploy)",
    )
    parser.add_argument("--erase", action="store_true", help="Erase app code")
    parser.add_argument("--fd", action="store_true", help="Use FD mode")
    parser.add_argument(
        "--only",
        action="store_true",
        help="Only flash a single ECU. ONLY USED FOR DEVELOPMENT AND TESTING, NOT ON CAR OR BUCK",
    )
    parser.add_argument(
        "--data_bitrate", type=int, default=1000000, help="CAN FD data bitrate"
    )
    parser.add_argument(
        "--max_workers",
        type=int,
        default=None,
        help="Max boards to program at once (default: all). Lower it if the bus is overloaded.",
    )
    args = parser.parse_args()

    # Load config and binary.
    # convert to dict then list to remove duplicates while preserving order.
    # this removes the hash-seed coin flip but makes it deterministic and repeatable.
    c: list[boards.Board] = list(
        dict.fromkeys(
            board
            for config_name in args.config.split(",")
            for board in boards.CONFIGS[config_name.strip()]
        )
    )

    fdcan_args = {
        "sjw_abr": 10,
        "tseg1_abr": 29,
        "tseg2_abr": 10,
        "sam_abr": 1,
        "sjw_dbr": 10,
        "tseg1_dbr": 29,
        "tseg2_dbr": 10,
        "output_mode": 1,
    }

    with can.ThreadSafeBus(
        interface=args.bus,
        channel=args.channel,
        fd=args.fd,
        bitrate=args.bit_rate,
        data_bitrate=args.data_bitrate,
        app_name=None,
        **(fdcan_args if args.fd else {}),
    ) as bus:
        router = can_router.CanRouter(c + boards.hexray_boards)
        watcher = drop_watcher.PowerCyclerDropWatcher()
        with can.Notifier(bus, [router, watcher, can.BLFWriter("can_log.blf")]):
            if args.erase:
                erase(bus=bus, configs=c, is_fd=args.fd, router=router)
            else:
                update(
                    bus=bus, configs=c, build_dir=args.build, is_fd=args.fd, only=args.only, router=router,
                    watcher=watcher, max_workers=args.max_workers,
                )
