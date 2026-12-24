"""Config flow for Limen Cavet (manual IP + token and mDNS Zeroconf discovery)."""

from __future__ import annotations

from typing import Any

import voluptuous as vol
from homeassistant import config_entries
from homeassistant.components.zeroconf import ZeroconfServiceInfo
from homeassistant.const import CONF_HOST, CONF_PORT
from homeassistant.helpers.aiohttp_client import async_get_clientsession

from .api import CavetClient
from .const import CONF_TOKEN, DEFAULT_PORT, DOMAIN


class CavetConfigFlow(config_entries.ConfigFlow, domain=DOMAIN):
    VERSION = 1

    def __init__(self) -> None:
        self._discovered_host: str | None = None
        self._discovered_port: int = DEFAULT_PORT
        self._discovered_id: str | None = None

    async def async_step_user(self, user_input: dict[str, Any] | None = None):
        errors: dict[str, str] = {}
        if user_input is not None:
            host = user_input[CONF_HOST]
            port = user_input.get(CONF_PORT, DEFAULT_PORT)
            token = user_input[CONF_TOKEN]
            try:
                client = CavetClient(host, token, async_get_clientsession(self.hass), port=port)
                state = await client.get_state()
            except Exception:
                errors["base"] = "cannot_connect"
            else:
                await self.async_set_unique_id(state.device_id)
                self._abort_if_unique_id_configured(
                    updates={CONF_HOST: host, CONF_PORT: port, CONF_TOKEN: token}
                )
                return self.async_create_entry(
                    title=f"Cavet ({state.device_id})",
                    data={CONF_HOST: host, CONF_PORT: port, CONF_TOKEN: token},
                )

        schema = vol.Schema(
            {
                vol.Required(CONF_HOST): str,
                vol.Required(CONF_TOKEN): str,
                vol.Optional(CONF_PORT, default=DEFAULT_PORT): int,
            }
        )
        return self.async_show_form(step_id="user", data_schema=schema, errors=errors)

    async def async_step_zeroconf(self, discovery_info: ZeroconfServiceInfo):
        self._discovered_host = str(discovery_info.host)
        self._discovered_port = int(discovery_info.port or DEFAULT_PORT)
        self._discovered_id = discovery_info.properties.get("id") or discovery_info.name.split(".")[0]

        await self.async_set_unique_id(self._discovered_id)
        self._abort_if_unique_id_configured(
            updates={CONF_HOST: self._discovered_host, CONF_PORT: self._discovered_port}
        )
        self.context["title_placeholders"] = {"name": self._discovered_id}
        return await self.async_step_zeroconf_confirm()

    async def async_step_zeroconf_confirm(self, user_input: dict[str, Any] | None = None):
        errors: dict[str, str] = {}
        if user_input is not None and self._discovered_host:
            token = user_input[CONF_TOKEN]
            try:
                client = CavetClient(
                    self._discovered_host,
                    token,
                    async_get_clientsession(self.hass),
                    port=self._discovered_port,
                )
                await client.get_state()
            except Exception:
                errors["base"] = "cannot_connect"
            else:
                return self.async_create_entry(
                    title=f"Cavet ({self._discovered_id})",
                    data={
                        CONF_HOST: self._discovered_host,
                        CONF_PORT: self._discovered_port,
                        CONF_TOKEN: token,
                    },
                )
        schema = vol.Schema({vol.Required(CONF_TOKEN): str})
        return self.async_show_form(
            step_id="zeroconf_confirm",
            data_schema=schema,
            description_placeholders={"name": self._discovered_id or "Cavet"},
            errors=errors,
        )
