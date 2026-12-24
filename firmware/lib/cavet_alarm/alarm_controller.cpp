#include "alarm_controller.h"

#include <cstdio>
#include <cstring>

namespace cavet {

const char* status_to_string(AlarmStatus status) {
    switch (status) {
        case AlarmStatus::Disarmed:
            return "disarmed";
        case AlarmStatus::Arming:
            return "arming";
        case AlarmStatus::ArmedHome:
            return "armed_home";
        case AlarmStatus::ArmedAway:
            return "armed_away";
        case AlarmStatus::Pending:
            return "pending";
        case AlarmStatus::Triggered:
            return "triggered";
    }
    return "disarmed";
}

AlarmController::AlarmController() {
    for (size_t i = 0; i < kNumZones; ++i) {
        state_.zones[i].id = static_cast<uint8_t>(i + 1);
        std::snprintf(state_.zones[i].name, sizeof(state_.zones[i].name), "Zone %u", static_cast<unsigned>(i + 1));
        state_.zones[i].nc = true;
        state_.zones[i].debounce_ms = 50;
        state_.zones[i].bypassed = false;
        state_.zones[i].perimeter = true;
        state_.zones[i].triggered = false;
        state_.zones[i].trip_count = 0;
    }
}

void AlarmController::configure_zone(
    uint8_t zone_id,
    const char* name,
    bool nc,
    uint32_t debounce_ms,
    bool bypassed,
    bool perimeter) {
    if (zone_id < 1 || zone_id > kNumZones) {
        return;
    }
    auto& z = state_.zones[zone_id - 1];
    if (name != nullptr && name[0] != '\0') {
        std::strncpy(z.name, name, sizeof(z.name) - 1);
        z.name[sizeof(z.name) - 1] = '\0';
    }
    z.nc = nc;
    z.debounce_ms = debounce_ms;
    z.bypassed = bypassed;
    z.perimeter = perimeter;
}

void AlarmController::set_zone_bypass(uint8_t zone_id, bool bypassed) {
    if (zone_id < 1 || zone_id > kNumZones) {
        return;
    }
    state_.zones[zone_id - 1].bypassed = bypassed;
}

void AlarmController::set_zone_polarity(uint8_t zone_id, bool nc) {
    if (zone_id < 1 || zone_id > kNumZones) {
        return;
    }
    state_.zones[zone_id - 1].nc = nc;
}

void AlarmController::set_zone_debounce(uint8_t zone_id, uint32_t debounce_ms) {
    if (zone_id < 1 || zone_id > kNumZones) {
        return;
    }
    state_.zones[zone_id - 1].debounce_ms = debounce_ms;
}

void AlarmController::set_delays(uint32_t exit_delay_s, uint32_t entry_delay_s, uint32_t max_siren_s) {
    state_.exit_delay_s = exit_delay_s;
    state_.entry_delay_s = entry_delay_s;
    state_.max_siren_s = max_siren_s;
}

void AlarmController::command_disarm(uint32_t now_ms) {
    state_.status = AlarmStatus::Disarmed;
    state_.siren_active = false;
    state_since_ms_ = now_ms;
}

void AlarmController::command_arm_home(uint32_t now_ms) {
    state_.status = AlarmStatus::ArmedHome;
    state_.siren_active = false;
    state_since_ms_ = now_ms;
}

void AlarmController::command_arm_away(uint32_t now_ms) {
    state_.siren_active = false;
    state_since_ms_ = now_ms;
    if (state_.exit_delay_s > 0U) {
        state_.status = AlarmStatus::Arming;
    } else {
        state_.status = AlarmStatus::ArmedAway;
    }
}

void AlarmController::command_trigger(uint32_t now_ms) {
    enter_triggered(now_ms);
}

void AlarmController::set_siren(bool active, uint32_t now_ms) {
    state_.siren_active = active;
    if (active) {
        siren_since_ms_ = now_ms;
    }
}

void AlarmController::set_aux(bool active) {
    state_.aux_active = active;
}

void AlarmController::enter_triggered(uint32_t now_ms) {
    state_.status = AlarmStatus::Triggered;
    state_.siren_active = true;
    state_since_ms_ = now_ms;
    siren_since_ms_ = now_ms;
}

bool AlarmController::any_active_zone_tripped(bool perimeter_only) const {
    for (size_t i = 0; i < kNumZones; ++i) {
        const auto& z = state_.zones[i];
        if (z.bypassed) {
            continue;
        }
        if (perimeter_only && !z.perimeter) {
            continue;
        }
        if (z.triggered) {
            return true;
        }
    }
    return false;
}

void AlarmController::tick(uint32_t now_ms, const SensorInput& input) {
    state_.tamper = input.tamper;

    // 1. Update all 8 wired zones with polarity and debounce filtering.
    for (size_t i = 0; i < kNumZones; ++i) {
        auto& z = state_.zones[i];
        auto& db = debounce_[i];
        const bool raw_tripped = z.nc ? !input.loop_closed[i] : input.loop_closed[i];

        if (raw_tripped == z.triggered) {
            db.last_raw_tripped = raw_tripped;
            db.raw_change_ms = now_ms;
        } else {
            if (raw_tripped != db.last_raw_tripped) {
                db.last_raw_tripped = raw_tripped;
                db.raw_change_ms = now_ms;
            }
            if (now_ms - db.raw_change_ms >= z.debounce_ms) {
                z.triggered = raw_tripped;
                if (z.triggered) {
                    ++z.trip_count;
                }
            }
        }
    }

    // 2. Advance local alarm state machine.
    switch (state_.status) {
        case AlarmStatus::Disarmed:
            break;

        case AlarmStatus::Arming:
            if (now_ms - state_since_ms_ >= state_.exit_delay_s * 1000U) {
                state_.status = AlarmStatus::ArmedAway;
                state_since_ms_ = now_ms;
            }
            break;

        case AlarmStatus::ArmedHome:
            if (state_.tamper) {
                enter_triggered(now_ms);
            } else if (any_active_zone_tripped(true)) {
                if (state_.entry_delay_s > 0U) {
                    state_.status = AlarmStatus::Pending;
                    state_since_ms_ = now_ms;
                } else {
                    enter_triggered(now_ms);
                }
            }
            break;

        case AlarmStatus::ArmedAway:
            if (state_.tamper) {
                enter_triggered(now_ms);
            } else if (any_active_zone_tripped(false)) {
                if (state_.entry_delay_s > 0U) {
                    state_.status = AlarmStatus::Pending;
                    state_since_ms_ = now_ms;
                } else {
                    enter_triggered(now_ms);
                }
            }
            break;

        case AlarmStatus::Pending:
            if (now_ms - state_since_ms_ >= state_.entry_delay_s * 1000U) {
                enter_triggered(now_ms);
            }
            break;

        case AlarmStatus::Triggered:
            break;
    }

    // 3. Enforce automatic siren safety timeout so the sounder never stays stuck on.
    if (state_.siren_active && state_.max_siren_s > 0U) {
        if (now_ms - siren_since_ms_ >= state_.max_siren_s * 1000U) {
            state_.siren_active = false;
        }
    }
}

}  // namespace cavet
