"""Switch entities for Limen Cavet isolated outputs (OUT1 siren/strobe, OUT2 aux/keyswitch)."""

from __future__ import annotations

from homeassistant.components.switch import SwitchEntity
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant
from homeassistant.helpers.entity_platform import AddEntitiesCallback
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from .const import DOMAIN
from .coordinator import CavetCoordinator


async def async_setup_entry(
    hass: HomeAssistant, entry: ConfigEntry, async_add_entities: AddEntitiesCallback
) -> None:
    coordinator: CavetCoordinator = hass.data[DOMAIN][entry.entry_id]
    async_add_entities([CavetSirenSwitch(coordinator), CavetAuxSwitch(coordinator)])


class CavetSirenSwitch(CoordinatorEntity[CavetCoordinator], SwitchEntity):
    def __init__(self, coordinator: CavetCoordinator) -> None:
        super().__init__(coordinator)
        self._attr_unique_id = f"{coordinator.data.device_id}_siren"
        self._attr_name = f"Cavet {coordinator.data.device_id} Siren"

    @property
    def is_on(self) -> bool:
        return self.coordinator.data.siren_active

    async def async_turn_on(self, **kwargs) -> None:
        await self.coordinator.client.set_siren(True)
        await self.coordinator.async_request_refresh()

    async def async_turn_off(self, **kwargs) -> None:
        await self.coordinator.client.set_siren(False)
        await self.coordinator.async_request_refresh()


class CavetAuxSwitch(CoordinatorEntity[CavetCoordinator], SwitchEntity):
    def __init__(self, coordinator: CavetCoordinator) -> None:
        super().__init__(coordinator)
        self._attr_unique_id = f"{coordinator.data.device_id}_aux"
        self._attr_name = f"Cavet {coordinator.data.device_id} Aux Output"

    @property
    def is_on(self) -> bool:
        return self.coordinator.data.aux_active

    async def async_turn_on(self, **kwargs) -> None:
        await self.coordinator.client.set_aux(True)
        await self.coordinator.async_request_refresh()

    async def async_turn_off(self, **kwargs) -> None:
        await self.coordinator.client.set_aux(False)
        await self.coordinator.async_request_refresh()
