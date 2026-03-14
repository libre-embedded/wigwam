"""
A module implementing an interface for PCM audio development.
"""

# built-in
import asyncio
from io import BytesIO

# third-party
from apothecary.generated.custom.struct_receiver import RECEIVER
from apothecary.subprocess.wigwam.base import WigwamTask
from apothecary.subprocess.wigwam.boot import boot_wigwam
from runtimepy.net.arbiter import AppInfo


def custom_message_handler(stream: BytesIO) -> bool:
    """Handle custom messages."""

    RECEIVER.logger.info("custom message: %s", stream.read())
    return True


async def dev(app: AppInfo) -> int:
    """A developmental application."""

    RECEIVER.add_non_struct_handler(custom_message_handler)

    # Boot wigwam.
    task = list(app.search_tasks(WigwamTask))[0]
    transport, inst = await boot_wigwam(task)

    del transport
    del inst

    while not app.stop.is_set():
        await asyncio.sleep(0.1)

    return 0
