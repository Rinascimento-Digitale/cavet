"""DataUpdateCoordinator for Limen Cavet."""

from __future__ import annotations

from datetime import timedelta
import logging

from homeassistant.core import HomeAssistant
from homeassistant.helpers.update_coordinator import DataUpdateCoordinator, UpdateFailed

from .api import CavetClient, CavetState
from .const import DOMAIN, SCAN_INTERVAL_SECONDS

_LOGGER = logging.getLogger(__name__)


class CavetCoordinator(DataUpdateCoordinator[CavetState]):
    def __init__(self, hass: HomeAssistant, client: CavetClient) -> None:
        super().__init__(
            hass,
            _LOGGER,
            name=DOMAIN,
            update_interval=timedelta(seconds=SCAN_INTERVAL_SECONDS),
        )
        self.client = client

    async def _async_update_data(self) -> CavetState:
        try:
            return await self.client.get_state()
        except Exception as err:
            raise UpdateFailed(f"Failed to poll Cavet board: {err}") from err
