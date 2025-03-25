"""
A module implementing process tasks for individual programs.
"""

# built-in
from pathlib import Path

# pylint: disable=import-error
from apothecary.subprocess.task import ProcessTask

# pylint: enable=import-error
from runtimepy.net.arbiter.task import TaskFactory

VARIANT = "debug"


def get_bin(name: str, variant: str = VARIANT) -> Path:
    """Locate a built binary."""

    return Path(__file__).parent.parent.joinpath(
        "build", variant, "apps", f"{name}.elf"
    )


class WigwamTask(ProcessTask):  # type: ignore
    """A task that manages a command-line invocation."""

    auto_start = False

    exec_args = [str(get_bin("wigwam")), "cobs"]


class Wigwam(TaskFactory[WigwamTask]):
    """A task factory stub."""

    kind = WigwamTask
