#pragma once

#include <cstddef>
#include <cstdint>

namespace cavet {

constexpr size_t kNumZones = 8;

enum class AlarmStatus : uint8_t {
    Disarmed = 0,
    Arming = 1,
    ArmedHome = 2,
    ArmedAway = 3,
    Pending = 4,
    Triggered = 5,
};

const char* status_to_string(AlarmStatus status);

struct ZoneState {
    uint8_t id = 1;
    char name[24] = "Zone";
    bool nc = true;
    uint32_t debounce_ms = 50;
    bool bypassed = false;
    bool perimeter = true;
    bool triggered = false;
    uint32_t trip_count = 0;
};

struct SensorInput {
    // True when the external 12V loop is electrically closed (optocoupler conducting).
    bool loop_closed[kNumZones] = {true, true, true, true, true, true, true, true};
    bool tamper = false;
};

struct AlarmState {
    AlarmStatus status = AlarmStatus::Disarmed;
    bool siren_active = false;
    bool aux_active = false;
    bool tamper = false;
    uint32_t exit_delay_s = 30;
    uint32_t entry_delay_s = 20;
    uint32_t max_siren_s = 180;
    ZoneState zones[kNumZones];
};

class AlarmController {
public:
    AlarmController();

    void configure_zone(
        uint8_t zone_id,
        const char* name,
        bool nc,
        uint32_t debounce_ms,
        bool bypassed = false,
        bool perimeter = true);

    void set_zone_bypass(uint8_t zone_id, bool bypassed);
    void set_zone_polarity(uint8_t zone_id, bool nc);
    void set_zone_debounce(uint8_t zone_id, uint32_t debounce_ms);

    void set_delays(uint32_t exit_delay_s, uint32_t entry_delay_s, uint32_t max_siren_s);

    void command_disarm(uint32_t now_ms);
    void command_arm_home(uint32_t now_ms);
    void command_arm_away(uint32_t now_ms);
    void command_trigger(uint32_t now_ms);

    void set_siren(bool active, uint32_t now_ms);
    void set_aux(bool active);

    void tick(uint32_t now_ms, const SensorInput& input);

    const AlarmState& state() const { return state_; }

private:
    struct DebounceTracker {
        bool last_raw_tripped = false;
        uint32_t raw_change_ms = 0;
    };

    bool any_active_zone_tripped(bool perimeter_only) const;
    void enter_triggered(uint32_t now_ms);

    AlarmState state_;
    DebounceTracker debounce_[kNumZones];
    uint32_t state_since_ms_ = 0;
    uint32_t siren_since_ms_ = 0;
};

}  // namespace cavet
