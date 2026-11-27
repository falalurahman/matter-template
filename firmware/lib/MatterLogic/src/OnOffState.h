// OnOffState.h — hardware-independent state for a Matter On/Off endpoint.
//
// Pure C++17: no Arduino, ESP-IDF or Matter SDK includes, so it compiles on the
// host and is covered by the unit tests in test/ (pio test -e native).
//
// MatterLight owns one OnOffState. Every write to the OnOff attribute, whether
// it comes from a controller (Apple Home, Google Home...) or from the firmware
// itself, reaches handleAttributeWrite(). That keeps a single path from "the
// attribute changed" to "drive the hardware".

#pragma once

#include <cstdint>
#include <functional>

namespace matter_logic {

// Matter spec IDs (Application Cluster Specification, On/Off cluster).
constexpr uint32_t kOnOffClusterId   = 0x0006;
constexpr uint32_t kOnOffAttributeId = 0x0000;

constexpr bool isOnOffAttribute(uint32_t clusterId, uint32_t attributeId) {
    return clusterId == kOnOffClusterId && attributeId == kOnOffAttributeId;
}

class OnOffState {
public:
    using Listener = std::function<void(bool on)>;

    explicit OnOffState(bool initial = false) : _on(initial) {}

    bool isOn() const { return _on; }

    // Called whenever the state actually changes (not for repeated writes of
    // the same value). Use it to drive a GPIO, relay, LED...
    void onChange(Listener listener) { _listener = std::move(listener); }

    // True if writing `on` would change the state, i.e. the firmware needs to
    // push an attribute update to the Matter stack.
    bool needsUpdate(bool on) const { return on != _on; }

    // Apply a new value. Returns true if the state changed; the listener is
    // notified only in that case.
    bool apply(bool on) {
        if (on == _on) return false;
        _on = on;
        if (_listener) _listener(_on);
        return true;
    }

    // Entry point for the Matter attribute-update callback. Writes to the OnOff
    // attribute are applied; writes to any other attribute on the endpoint
    // (e.g. Identify, Groups) are accepted without touching the state.
    // Returns true when the write is accepted, which is always the case today;
    // return false here to reject a write (the SDK then rejects the command).
    bool handleAttributeWrite(uint32_t clusterId, uint32_t attributeId, bool value) {
        if (isOnOffAttribute(clusterId, attributeId)) apply(value);
        return true;
    }

private:
    bool     _on;
    Listener _listener;
};

}  // namespace matter_logic
