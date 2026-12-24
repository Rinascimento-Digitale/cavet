package hub

import (
	"encoding/json"
	"errors"
	"testing"
)

func TestHubRegisterUpdateAndCommand(t *testing.T) {
	h := New()
	var received []byte
	h.Register("cavet-a1b2", func(payload []byte) error {
		received = append([]byte(nil), payload...)
		return nil
	})

	h.UpdateState(DeviceState{
		DeviceID:    "cavet-a1b2",
		Status:      "armed_away",
		SirenActive: false,
		Zones: []ZoneState{
			{ID: 1, Name: "Front Door", NC: true, Triggered: false},
		},
	})

	list := h.List()
	if len(list) != 1 || !list[0].Online || list[0].Status != "armed_away" {
		t.Fatalf("unexpected device list: %+v", list)
	}

	if err := h.SendCommand("cavet-a1b2", map[string]any{"action": "disarm"}); err != nil {
		t.Fatalf("unexpected send error: %v", err)
	}
	var got map[string]any
	if err := json.Unmarshal(received, &got); err != nil {
		t.Fatalf("invalid command json: %v", err)
	}
	if got["action"] != "disarm" {
		t.Fatalf("expected action=disarm, got %v", got["action"])
	}

	h.Unregister("cavet-a1b2")
	if err := h.SendCommand("cavet-a1b2", map[string]any{"action": "arm_home"}); !errors.Is(err, ErrDeviceOffline) {
		t.Fatalf("expected ErrDeviceOffline, got %v", err)
	}
}
