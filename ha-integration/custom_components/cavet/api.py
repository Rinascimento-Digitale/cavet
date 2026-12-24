"""Authenticated local HTTP API client for Limen Cavet wired alarm retrofit boards."""

from __future__ import annotations

from dataclasses import dataclass, field
from typing import Any

import aiohttp


@dataclass(slots=True)
class CavetZone:
    id: int
    name: str
    nc: bool
    debounce_ms: int
    bypassed: bool
    perimeter: bool
    triggered: bool
    trip_count: int

    @classmethod
    def from_dict(cls, data: dict[str, Any]) -> CavetZone:
        zone_id = int(data.get("id", 1))
        return cls(
            id=zone_id,
            name=str(data.get("name", f"Zone {zone_id}")),
            nc=bool(data.get("nc", True)),
            debounce_ms=int(data.get("debounce_ms", 50)),
            bypassed=bool(data.get("bypassed", False)),
            perimeter=bool(data.get("perimeter", True)),
            triggered=bool(data.get("triggered", False)),
            trip_count=int(data.get("trip_count", 0)),
        )


@dataclass(slots=True)
class CavetState:
    device_id: str
    status: str
    siren_active: bool
    aux_active: bool
    tamper: bool
    exit_delay_s: int
    entry_delay_s: int
    max_siren_s: int
    uptime_s: int
    zones: list[CavetZone] = field(default_factory=list)

    @classmethod
    def from_dict(cls, data: dict[str, Any]) -> CavetState:
        raw_zones = data.get("zones") or []
        zones = [CavetZone.from_dict(z) for z in raw_zones if isinstance(z, dict)]
        return cls(
            device_id=str(data.get("device_id", "cavet")),
            status=str(data.get("status", "disarmed")),
            siren_active=bool(data.get("siren_active", False)),
            aux_active=bool(data.get("aux_active", False)),
            tamper=bool(data.get("tamper", False)),
            exit_delay_s=int(data.get("exit_delay_s", 30)),
            entry_delay_s=int(data.get("entry_delay_s", 20)),
            max_siren_s=int(data.get("max_siren_s", 180)),
            uptime_s=int(data.get("uptime_s", 0)),
            zones=zones,
        )

    def zone(self, zone_id: int) -> CavetZone | None:
        for z in self.zones:
            if z.id == zone_id:
                return z
        return None


class CavetClient:
    """Async HTTP client talking directly to a Cavet board on the local LAN."""

    def __init__(self, host: str, token: str, session: aiohttp.ClientSession, port: int = 80) -> None:
        self._base_url = f"http://{host}:{port}"
        self._headers = {"Authorization": f"Bearer {token}"}
        self._session = session

    async def get_state(self) -> CavetState:
        async with self._session.get(
            f"{self._base_url}/api/v1/state",
            headers=self._headers,
            timeout=aiohttp.ClientTimeout(total=5),
        ) as resp:
            resp.raise_for_status()
            payload = await resp.json()
            return CavetState.from_dict(payload)

    async def send_command(self, command: dict[str, Any]) -> CavetState:
        async with self._session.post(
            f"{self._base_url}/api/v1/command",
            headers=self._headers,
            json=command,
            timeout=aiohttp.ClientTimeout(total=5),
        ) as resp:
            resp.raise_for_status()
            payload = await resp.json()
            return CavetState.from_dict(payload)

    async def disarm(self) -> CavetState:
        return await self.send_command({"action": "disarm"})

    async def arm_home(self) -> CavetState:
        return await self.send_command({"action": "arm_home"})

    async def arm_away(self) -> CavetState:
        return await self.send_command({"action": "arm_away"})

    async def trigger(self) -> CavetState:
        return await self.send_command({"action": "trigger"})

    async def set_siren(self, active: bool) -> CavetState:
        return await self.send_command({"siren": active})

    async def set_aux(self, active: bool) -> CavetState:
        return await self.send_command({"aux": active})

    async def set_zone_bypass(self, zone_id: int, bypassed: bool) -> CavetState:
        return await self.send_command({"zone_id": zone_id, "bypassed": bypassed})
