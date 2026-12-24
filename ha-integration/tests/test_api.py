"""Unit tests for the Cavet Home Assistant authenticated local API client."""

from __future__ import annotations

import asyncio
import importlib.util
import sys
from pathlib import Path
from typing import Any

_API_PATH = Path(__file__).resolve().parents[1] / "custom_components" / "cavet" / "api.py"
_SPEC = importlib.util.spec_from_file_location("cavet_api", _API_PATH)
assert _SPEC and _SPEC.loader
_MOD = importlib.util.module_from_spec(_SPEC)
sys.modules["cavet_api"] = _MOD
_SPEC.loader.exec_module(_MOD)
CavetState = _MOD.CavetState
CavetClient = _MOD.CavetClient


class _FakeResponse:
    def __init__(self, payload: dict[str, Any]) -> None:
        self._payload = payload

    def raise_for_status(self) -> None:
        return None

    async def json(self) -> dict[str, Any]:
        return self._payload

    async def __aenter__(self) -> _FakeResponse:
        return self

    async def __aexit__(self, *args: Any) -> None:
        return None


class _FakeSession:
    def __init__(self, payload: dict[str, Any]) -> None:
        self._payload = payload
        self.requests: list[tuple[str, str, dict[str, str], dict[str, Any] | None]] = []

    def get(self, url: str, headers: dict[str, str] | None = None, **kwargs: Any) -> _FakeResponse:
        self.requests.append(("GET", url, headers or {}, None))
        return _FakeResponse(self._payload)

    def post(
        self,
        url: str,
        headers: dict[str, str] | None = None,
        json: dict[str, Any] | None = None,
        **kwargs: Any,
    ) -> _FakeResponse:
        self.requests.append(("POST", url, headers or {}, json))
        return _FakeResponse(self._payload)


def _sample_payload() -> dict[str, Any]:
    return {
        "device_id": "cavet-3c91",
        "status": "armed_away",
        "siren_active": False,
        "aux_active": True,
        "tamper": False,
        "exit_delay_s": 30,
        "entry_delay_s": 20,
        "max_siren_s": 180,
        "uptime_s": 3600,
        "zones": [
            {
                "id": 1,
                "name": "Front Door",
                "nc": True,
                "debounce_ms": 50,
                "bypassed": False,
                "perimeter": True,
                "triggered": True,
                "trip_count": 3,
            },
            {
                "id": 2,
                "name": "Living PIR",
                "nc": True,
                "debounce_ms": 50,
                "bypassed": True,
                "perimeter": False,
                "triggered": False,
                "trip_count": 0,
            },
        ],
    }


def test_cavet_state_parsing() -> None:
    st = CavetState.from_dict(_sample_payload())
    assert st.device_id == "cavet-3c91"
    assert st.status == "armed_away"
    assert st.siren_active is False
    assert st.aux_active is True
    assert st.tamper is False
    assert st.max_siren_s == 180
    assert len(st.zones) == 2
    z1 = st.zone(1)
    assert z1 is not None
    assert z1.name == "Front Door"
    assert z1.triggered is True
    assert z1.trip_count == 3
    z2 = st.zone(2)
    assert z2 is not None
    assert z2.bypassed is True
    assert st.zone(9) is None


def test_cavet_client_auth_and_actions() -> None:
    session = _FakeSession(_sample_payload())
    client = CavetClient("192.168.1.90", "secret-token", session, port=80)

    st = asyncio.run(client.get_state())
    assert st.status == "armed_away"
    assert session.requests[0] == (
        "GET",
        "http://192.168.1.90:80/api/v1/state",
        {"Authorization": "Bearer secret-token"},
        None,
    )

    asyncio.run(client.disarm())
    assert session.requests[1][3] == {"action": "disarm"}

    asyncio.run(client.arm_home())
    assert session.requests[2][3] == {"action": "arm_home"}

    asyncio.run(client.arm_away())
    assert session.requests[3][3] == {"action": "arm_away"}

    asyncio.run(client.set_siren(True))
    assert session.requests[4][3] == {"siren": True}

    asyncio.run(client.set_aux(False))
    assert session.requests[5][3] == {"aux": False}

    asyncio.run(client.set_zone_bypass(2, True))
    assert session.requests[6][3] == {"zone_id": 2, "bypassed": True}
