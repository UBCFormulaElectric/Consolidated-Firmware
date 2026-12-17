"""
drop_watcher.py
-----------------
Detects a board that powers the others (VC) dropping out of its bootloader into its app mid-flash.

The VC's app turns the efuses off on startup, so if the VC resets and boots its app while other boards
are still flashing, every board it powers is power cycled and boots back into its app. Their sessions
would otherwise sit waiting for replies until their retries time out.

Watching for the VC's app ID is enough: the bootloader never sends it, so once the VC is confirmed in
its bootloader, any frame with that ID means its app is running.
(The bootloader's 10Hz status is not usable here, it goes quiet on purpose while the VC is updating.)
"""

import threading
from typing import Iterable, Optional

import can

import boards


class PowerCyclerDropWatcher(can.Listener):
    """
    can.Notifier listener that sets `dropped` when a watched board's app ID shows up on the bus.
    Called on the Notifier's reader thread for every message, so it must not block.
    """

    def __init__(self) -> None:
        self._lock = threading.Lock()
        self._app_id_to_board: dict[int, boards.Board] = {}
        self.dropped = threading.Event()
        self.dropped_board: Optional[boards.Board] = None

    def arm(self, boards_to_watch: Iterable[boards.Board]) -> None:
        """
        Start watching. Only call once these boards are confirmed in their bootloader,
        or their normal app traffic will be mistaken for a drop.

        :param boards_to_watch: Boards whose app starting would power cycle the others.
        """
        with self._lock:
            self._app_id_to_board = {board.app_id_range_start: board for board in boards_to_watch}

    def disarm(self) -> None:
        """
        Stop watching. Call before sending the watched boards GO_TO_APP, since their app starting
        is then expected. Does not clear `dropped`.
        """
        with self._lock:
            self._app_id_to_board = {}

    @property
    def armed(self) -> bool:
        with self._lock:
            return bool(self._app_id_to_board)

    def on_message_received(self, msg: can.Message) -> None:
        if self.dropped.is_set():
            return
        with self._lock:
            board = self._app_id_to_board.get(msg.arbitration_id)
        if board is not None:
            self.dropped_board = board
            self.dropped.set()
