#include "mqtt_pub.hpp"
#include "telemetry.pb.h"
#include <mosquitto.h>
#include <string>

namespace {

void on_connect_v5(mosquitto*, void* userdata, int rc, int, const mosquitto_property*) {
    auto* self = static_cast<MqttPublisher*>(userdata);
    if (self != nullptr) {
        self->set_connected(rc == 0);
    }
}

void on_disconnect_v5(mosquitto*, void* userdata, int, const mosquitto_property*) {
    auto* self = static_cast<MqttPublisher*>(userdata);
    if (self != nullptr) {
        self->set_connected(false);
    }
}

int publish_bytes(mosquitto* mosq, const char* topic, const void* data, int len) {
    return mosquitto_publish(mosq, nullptr, topic, len, data, 0, false);
}

} // namespace

int MqttPublisher::start(const char* host, int port, const char* ca, const char* cert,
                         const char* key) {
    mosquitto_lib_init();
    started_ = true;
    mosq_ = mosquitto_new("companiond", true, this);
    if (mosq_ == nullptr) {
        stop();
        return -1;
    }
    mosquitto_int_option(mosq_, MOSQ_OPT_PROTOCOL_VERSION, MQTT_PROTOCOL_V5);
    mosquitto_connect_v5_callback_set(mosq_, on_connect_v5);
    mosquitto_disconnect_v5_callback_set(mosq_, on_disconnect_v5);
    if (ca != nullptr && cert != nullptr && key != nullptr && ca[0] != '\0') {
        if (mosquitto_tls_set(mosq_, ca, nullptr, cert, key, nullptr) != MOSQ_ERR_SUCCESS) {
            stop();
            return -1;
        }
    }
    mosquitto_reconnect_delay_set(mosq_, 1, 8, true);
    if (mosquitto_connect_async(mosq_, host, port, 30) != MOSQ_ERR_SUCCESS) {
        connected_ = false;
    }
    return 0;
}

void MqttPublisher::stop() {
    if (mosq_ != nullptr) {
        mosquitto_disconnect(mosq_);
        mosquitto_destroy(mosq_);
        mosq_ = nullptr;
    }
    if (started_) {
        mosquitto_lib_cleanup();
        started_ = false;
    }
    connected_ = false;
}

void MqttPublisher::poll() {
    int rc = 0;
    if (mosq_ == nullptr) {
        return;
    }
    rc = mosquitto_loop(mosq_, 0, 1);
    if (rc == MOSQ_ERR_NO_CONN || rc == MOSQ_ERR_CONN_LOST) {
        mosquitto_reconnect_async(mosq_);
        connected_ = false;
    }
}

int MqttPublisher::publish_sample(const TelemetrySample& sample) {
    companion::Telemetry msg;
    std::string bytes;

    if (mosq_ == nullptr || !connected_) {
        return -1;
    }
    msg.set_seq(sample.frame.seq);
    msg.set_ts_ms(sample.frame.ts_ms);
    msg.set_roll(sample.frame.roll);
    msg.set_pitch(sample.frame.pitch);
    msg.set_yaw(sample.frame.yaw);
    msg.set_altitude(sample.frame.altitude);
    msg.set_state(state_name(sample.state));
    msg.set_crc_errors(sample.crc_errors);
    msg.set_dropped_frames(sample.dropped_frames);
    msg.set_uptime_s(sample.uptime_s);
    msg.set_active_slot(sample.slot);
    msg.set_hz(sample.hz);
    msg.set_mqtt_connected(connected_);
    msg.set_pressure_pa(sample.pressure_pa);
    msg.set_baro_altitude_m(sample.baro_altitude_m);
    msg.set_baro_temp_c(sample.baro_temp_c);
    msg.set_spi_whoami(sample.spi_whoami);
    msg.set_baro_ok(sample.baro_ok);
    msg.set_spi_ok(sample.spi_ok);
    if (!msg.SerializeToString(&bytes)) {
        return -1;
    }
    return publish_bytes(mosq_, "companion/telemetry", bytes.data(),
                         static_cast<int>(bytes.size())) == MOSQ_ERR_SUCCESS
               ? 0
               : -1;
}

int MqttPublisher::publish_status(const TelemetrySample& sample) {
    companion::Status msg;
    std::string bytes;

    if (mosq_ == nullptr || !connected_) {
        return -1;
    }
    msg.set_state(state_name(sample.state));
    msg.set_crc_errors(sample.crc_errors);
    msg.set_dropped_frames(sample.dropped_frames);
    msg.set_uptime_s(sample.uptime_s);
    msg.set_active_slot(sample.slot);
    msg.set_hz(sample.hz);
    msg.set_mqtt_connected(connected_);
    if (!msg.SerializeToString(&bytes)) {
        return -1;
    }
    return publish_bytes(mosq_, "companion/status", bytes.data(), static_cast<int>(bytes.size())) ==
                   MOSQ_ERR_SUCCESS
               ? 0
               : -1;
}
