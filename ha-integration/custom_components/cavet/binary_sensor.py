"""Binary sensor entities for Limen Cavet (8 wired zones + cabinet tamper)."""

from __future__ import annotations

from homeassistant.components.binary_sensor import BinarySensorDeviceClass, BinarySensorEntity
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant
from homeassistant.helpers.entity_platform import AddEntitiesCallback
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from .const import DOMAIN, NUM_ZONES
from .coordinator import CavetCoordinator


async def async_setup_entry(
    hass: HomeAssistant, entry: ConfigEntry, async_add_entities: AddEntitiesCallback
) -> None:
    coordinator: CavetCoordinator = hass.data[DOMAIN][entry.entry_id]
    entities: list[BinarySensorEntity] = [
        CavetZoneBinarySensor(coordinator, zone_id) for zone_id in range(1, NUM_ZONES + 1)
    ]
    entities.append(CavetTamperBinarySensor(coordinator))
    async_add_entities(entities)


class CavetZoneBinarySensor(CoordinatorEntity[CavetCoordinator], BinarySensorEntity):
    _attr_device_class = BinarySensorDeviceClass.OPENING

    def __init__(self, coordinator: CavetCoordinator, zone_id: int) -> None:
        super().__init__(coordinator)
        self._zone_id = zone_id
        self._attr_unique_id = f"{coordinator.data.device_id}_zone_{zone_id}"

    @property
    def name(self) -> str:
        z = self.coordinator.data.zone(self._zone_id)
        label = z.name if z else f"Zone {self._zone_id}"
        return f"Cavet {self.coordinator.data.device_id} {label}"

    @property
    def is_on(self) -> bool:
        z = self.coordinator.data.zone(self._zone_id)
        return z.triggered if z else False

    @property
    def extra_state_attributes(self) -> dict[str, object]:
        z = self.coordinator.data.zone(self._zone_id)
        if not z:
            return {"zone_id": self._zone_id}
        return {
            "zone_id": z.id,
            "nc": z.nc,
            "debounce_ms": z.debounce_ms,
            "bypassed": z.bypassed,
            "perimeter": z.perimeter,
            "trip_count": z.trip_count,
        }


class CavetTamperBinarySensor(CoordinatorEntity[CavetCoordinator], BinarySensorEntity):
    _attr_device_class = BinarySensorDeviceClass.TAMPER

    def __init__(self, coordinator: CavetCoordinator) -> None:
        super().__init__(coordinator)
        self._attr_unique_id = f"{coordinator.data.device_id}_tamper"
        self._attr_name = f"Cavet {coordinator.data.device_id} Tamper"

    @property
    def is_on(self) -> bool:
        return self.coordinator.data.tamper
