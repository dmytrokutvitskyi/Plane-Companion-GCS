#ifndef COMPANION_MQTT_PUB_HPP
#define COMPANION_MQTT_PUB_HPP

#include "runtime.hpp"

struct mosquitto;

class MqttPublisher {
  public:
    int start(const char* host, int port, const char* ca, const char* cert, const char* key);
    void stop();
    void poll();
    int publish_sample(const TelemetrySample& sample);
    int publish_status(const TelemetrySample& sample);
    bool connected() const {
        return connected_;
    }
    void set_connected(bool connected) {
        connected_ = connected;
    }

  private:
    mosquitto* mosq_{nullptr};
    bool connected_{false};
    bool started_{false};
};

#endif
