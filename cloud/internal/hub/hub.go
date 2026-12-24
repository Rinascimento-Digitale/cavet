package hub

import (
	"encoding/json"
	"errors"
	"sync"
	"time"
)

var ErrDeviceOffline = errors.New("device offline")

type ZoneState struct {
	ID         uint8  `json:"id"`
	Name       string `json:"name"`
	NC         bool   `json:"nc"`
	DebounceMs uint32 `json:"debounce_ms"`
	Bypassed   bool   `json:"bypassed"`
	Perimeter  bool   `json:"perimeter"`
	Triggered  bool   `json:"triggered"`
	TripCount  uint32 `json:"trip_count"`
}

type DeviceState struct {
	DeviceID     string      `json:"device_id"`
	Status       string      `json:"status"`
	SirenActive  bool        `json:"siren_active"`
	AuxActive    bool        `json:"aux_active"`
	Tamper       bool        `json:"tamper"`
	ExitDelayS   uint32      `json:"exit_delay_s"`
	EntryDelayS  uint32      `json:"entry_delay_s"`
	MaxSirenS    uint32      `json:"max_siren_s"`
	UptimeS      uint32      `json:"uptime_s"`
	Zones        []ZoneState `json:"zones"`
	Online       bool        `json:"online"`
	LastSeenUnix int64       `json:"last_seen_unix"`
}

type Sender func(payload []byte) error

type deviceEntry struct {
	state  DeviceState
	sender Sender
}

type Hub struct {
	mu      sync.RWMutex
	devices map[string]*deviceEntry
}

func New() *Hub {
	return &Hub{
		devices: make(map[string]*deviceEntry),
	}
}

func (h *Hub) Register(deviceID string, sender Sender) {
	h.mu.Lock()
	defer h.mu.Unlock()
	entry, ok := h.devices[deviceID]
	if !ok {
		entry = &deviceEntry{state: DeviceState{DeviceID: deviceID}}
		h.devices[deviceID] = entry
	}
	entry.sender = sender
	entry.state.Online = true
	entry.state.LastSeenUnix = time.Now().Unix()
}

func (h *Hub) Unregister(deviceID string) {
	h.mu.Lock()
	defer h.mu.Unlock()
	if entry, ok := h.devices[deviceID]; ok {
		entry.sender = nil
		entry.state.Online = false
	}
}

func (h *Hub) UpdateState(state DeviceState) {
	h.mu.Lock()
	defer h.mu.Unlock()
	entry, ok := h.devices[state.DeviceID]
	if !ok {
		entry = &deviceEntry{}
		h.devices[state.DeviceID] = entry
	}
	state.Online = entry.sender != nil
	state.LastSeenUnix = time.Now().Unix()
	entry.state = state
}

func (h *Hub) List() []DeviceState {
	h.mu.RLock()
	defer h.mu.RUnlock()
	out := make([]DeviceState, 0, len(h.devices))
	for _, entry := range h.devices {
		out = append(out, entry.state)
	}
	return out
}

func (h *Hub) SendCommand(deviceID string, command map[string]any) error {
	h.mu.RLock()
	entry, ok := h.devices[deviceID]
	var sender Sender
	if ok {
		sender = entry.sender
	}
	h.mu.RUnlock()

	if !ok || sender == nil {
		return ErrDeviceOffline
	}
	payload, err := json.Marshal(command)
	if err != nil {
		return err
	}
	return sender(payload)
}
