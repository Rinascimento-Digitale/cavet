package main

import (
	"embed"
	"encoding/json"
	"io/fs"
	"log"
	"net/http"
	"os"
	"strings"
	"sync"

	"github.com/gorilla/websocket"

	"github.com/Rinascimento-Digitale/cavet/cloud/internal/hub"
)

//go:embed web/*
var webFS embed.FS

type wsEnvelope struct {
	Type string          `json:"type"`
	Data json.RawMessage `json:"data"`
}

var upgrader = websocket.Upgrader{
	CheckOrigin: func(r *http.Request) bool { return true },
}

func main() {
	addr := os.Getenv("CAVET_ADDR")
	if addr == "" {
		addr = ":8080"
	}
	expectedToken := os.Getenv("CAVET_TOKEN")
	allowDev := os.Getenv("CAVET_ALLOW_INSECURE_DEV") == "true"
	if expectedToken == "" && !allowDev {
		log.Fatal("set CAVET_TOKEN or CAVET_ALLOW_INSECURE_DEV=true")
	}

	h := hub.New()
	mux := http.NewServeMux()

	mux.HandleFunc("/ws/device", func(w http.ResponseWriter, r *http.Request) {
		if expectedToken != "" && r.URL.Query().Get("token") != expectedToken {
			http.Error(w, "unauthorized", http.StatusUnauthorized)
			return
		}
		deviceID := strings.TrimSpace(r.URL.Query().Get("id"))
		if deviceID == "" {
			http.Error(w, "missing id", http.StatusBadRequest)
			return
		}
		conn, err := upgrader.Upgrade(w, r, nil)
		if err != nil {
			return
		}
		defer conn.Close()

		var writeMu sync.Mutex
		h.Register(deviceID, func(payload []byte) error {
			writeMu.Lock()
			defer writeMu.Unlock()
			return conn.WriteMessage(websocket.TextMessage, payload)
		})
		defer h.Unregister(deviceID)

		for {
			_, msg, err := conn.ReadMessage()
			if err != nil {
				return
			}
			var env wsEnvelope
			if err := json.Unmarshal(msg, &env); err == nil && env.Type == "state" {
				var st hub.DeviceState
				if err := json.Unmarshal(env.Data, &st); err == nil {
					if st.DeviceID == "" {
						st.DeviceID = deviceID
					}
					h.UpdateState(st)
				}
			}
		}
	})

	mux.HandleFunc("/api/devices", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/json")
		_ = json.NewEncoder(w).Encode(h.List())
	})

	mux.HandleFunc("/api/devices/", func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodPost {
			http.Error(w, "method not allowed", http.StatusMethodNotAllowed)
			return
		}
		trimmed := strings.TrimPrefix(r.URL.Path, "/api/devices/")
		parts := strings.Split(trimmed, "/")
		if len(parts) != 2 || parts[1] != "command" {
			http.NotFound(w, r)
			return
		}
		var cmd map[string]any
		if err := json.NewDecoder(r.Body).Decode(&cmd); err != nil {
			http.Error(w, "invalid json", http.StatusBadRequest)
			return
		}
		if err := h.SendCommand(parts[0], cmd); err != nil {
			http.Error(w, err.Error(), http.StatusBadGateway)
			return
		}
		w.Header().Set("Content-Type", "application/json")
		_, _ = w.Write([]byte(`{"ok":true}`))
	})

	sub, err := fs.Sub(webFS, "web")
	if err != nil {
		log.Fatal(err)
	}
	mux.Handle("/", http.FileServer(http.FS(sub)))

	log.Printf("cavet-cloud listening on %s", addr)
	log.Fatal(http.ListenAndServe(addr, mux))
}
