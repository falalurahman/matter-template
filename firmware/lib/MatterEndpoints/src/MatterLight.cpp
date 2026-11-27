// MatterLight.cpp — Matter On/Off Light endpoint

#include <sdkconfig.h>
#ifdef CONFIG_ESP_MATTER_ENABLE_DATA_MODEL

#include "MatterLight.h"
#include "MatterInit.h"

using namespace esp_matter;
using namespace esp_matter::endpoint;
using namespace chip::app::Clusters;

// The spec IDs used by the host-tested logic must match the SDK's.
static_assert(OnOff::Id == matter_logic::kOnOffClusterId, "On/Off cluster ID mismatch");
static_assert(OnOff::Attributes::OnOff::Id == matter_logic::kOnOffAttributeId,
              "OnOff attribute ID mismatch");

bool MatterLight::begin(bool initialState) {
    if (getEndPointId() != 0) {
        log_e("MatterLight: endpoint already created (id=%u)", getEndPointId());
        return false;
    }

    on_off_light::config_t cfg;
    cfg.on_off.on_off                   = initialState;
    cfg.on_off.lighting.start_up_on_off = nullptr;   // keep the last state across reboots

    // `this` is passed as priv_data so MatterInit::attrUpdateCB can find us.
    endpoint_t *ep = on_off_light::create(node::get(), &cfg, ENDPOINT_FLAG_NONE,
                                          static_cast<void *>(this));
    if (ep == nullptr) {
        log_e("MatterLight: failed to create endpoint");
        return false;
    }

    setEndPointId(endpoint::get_id(ep));
    // Sync the listener with the initial state (e.g. set the GPIO level).
    _state.apply(initialState);
    _started = true;
    log_i("MatterLight: endpoint_id=%u", getEndPointId());
    return true;
}

void MatterLight::end() {
    _started = false;
}

// Every write to an attribute on this endpoint arrives here (PRE_UPDATE),
// including the ones triggered by setOnOff() below.
bool MatterLight::attributeChangeCB(uint16_t endpoint_id, uint32_t cluster_id,
                                    uint32_t attribute_id, esp_matter_attr_val_t *val) {
    if (!_started) return false;
    if (matter_logic::isOnOffAttribute(cluster_id, attribute_id)) {
        log_i("MatterLight: ep=%u OnOff -> %s", endpoint_id, val->val.b ? "ON" : "OFF");
    }
    return _state.handleAttributeWrite(cluster_id, attribute_id, val->val.b);
}

bool MatterLight::setOnOff(bool on) {
    if (!_started) {
        log_e("MatterLight: begin() not called");
        return false;
    }
    if (!MatterInit::isStarted()) {
        log_e("MatterLight: MatterInit::start() not called");
        return false;
    }
    if (!_state.needsUpdate(on)) return true;

    // Updating the attribute reports the change to subscribed controllers and
    // triggers attributeChangeCB, which updates _state and notifies the listener.
    esp_matter_attr_val_t val = esp_matter_bool(on);
    if (!updateAttributeVal(OnOff::Id, OnOff::Attributes::OnOff::Id, &val)) {
        log_e("MatterLight: failed to update OnOff attribute");
        return false;
    }
    return true;
}

#endif // CONFIG_ESP_MATTER_ENABLE_DATA_MODEL
