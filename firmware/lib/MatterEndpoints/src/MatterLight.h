// MatterLight.h — Matter On/Off Light endpoint (device type 0x0100).
//
// Clusters on the endpoint (created by esp_matter::endpoint::on_off_light):
//   Identify (0x0003), Groups (0x0004), Scenes Management (0x0062),
//   On/Off (0x0006).
//
// State handling lives in matter_logic::OnOffState (lib/MatterLogic), which is
// unit-tested on the host. This class only connects it to the Matter SDK.
//
// Usage:
//   MatterLight light;
//   light.onChange([](bool on) { digitalWrite(LIGHT_PIN, on); });
//   light.begin(false);   // after MatterInit::init(), before MatterInit::start()
//   light.setOnOff(true); // after MatterInit::start()

#pragma once
#include <sdkconfig.h>
#ifdef CONFIG_ESP_MATTER_ENABLE_DATA_MODEL

#include <MatterEndPoint.h>
#include "OnOffState.h"

class MatterLight : public MatterEndPoint {
public:
    using Listener = matter_logic::OnOffState::Listener;

    MatterLight() {}
    ~MatterLight() { end(); }

    // Create the endpoint on the Matter node. Call after MatterInit::init()
    // and before MatterInit::start().
    bool begin(bool initialState = false);
    void end();

    // Called whenever the light turns on or off, whether the change came from
    // a Matter controller or from setOnOff(). Set it before begin().
    void onChange(Listener listener) { _state.onChange(std::move(listener)); }

    // Change the state from firmware (button, schedule...) and report it to
    // controllers. Requires MatterInit::start(). Returns false on failure.
    bool setOnOff(bool on);
    bool toggle() { return setOnOff(!isOn()); }
    bool isOn() const { return _state.isOn(); }

    // Called by MatterInit::attrUpdateCB for every attribute write on this endpoint.
    bool attributeChangeCB(uint16_t endpoint_id, uint32_t cluster_id,
                           uint32_t attribute_id, esp_matter_attr_val_t *val) override;

private:
    matter_logic::OnOffState _state;
    bool _started = false;
};

#endif // CONFIG_ESP_MATTER_ENABLE_DATA_MODEL
