#ifndef COMPANION_APP_HPP
#define COMPANION_APP_HPP

#include "baro_i2c.hpp"
#include "can_bus.hpp"
#include "frame_codec.h"
#include "iio_reader.hpp"
#include "imu_spi.hpp"
#include "ipc_server.hpp"
#include "mqtt_pub.hpp"
#include "runtime.hpp"
#include "state_machine.hpp"
#include "uart_bus.hpp"
#include "unique_fd.hpp"

class CompanionApp {
  public:
    int run();

  private:
    bool setup();
    void loop();
    void shutdown();
    void add_fd(int fd);
    void drop_fd(int fd);
    void handle_uart();
    void handle_can();
    void handle_ipc_listen();
    void handle_ipc_client();
    void drain_parser(uint64_t now_ms);
    void sample_iio(uint64_t now_ms);
    void sample_buses();
    void open_buses();
    void load_boot_slot();
    void accept_frame(const imu_frame_t& frame, uint64_t now_ms);
    void publish(uint64_t now_ms);
    void fill_status(IpcMsg* msg, uint64_t now_ms) const;
    TelemetrySample make_sample(uint64_t now_ms) const;
    void write_pidfile() const;

    const char* uart_path_{nullptr};
    const char* can_iface_{nullptr};
    const char* ipc_path_{nullptr};
    const char* slot_{nullptr};
    const char* run_dir_{nullptr};
    const char* spi_path_{nullptr};
    const char* i2c_path_{nullptr};
    char slot_buf_[4]{"A"};
    bool mqtt_enable_{true};

    imu_parser_t parser_{};
    StateMachine state_;
    TelemetryRing ring_;
    MqttPublisher mqtt_;
    UartBus uart_;
    CanBus can_;
    IpcServer ipc_;
    IioReader iio_{""};
    ImuSpi imu_spi_;
    BaroI2c baro_;
    bmp390_sample_t baro_sample_{};
    icm42688_sample_t spi_sample_{};
    bool baro_ok_{false};
    bool spi_ok_{false};
    UniqueFd timer_fd_;
    UniqueFd epoll_fd_;

    uint64_t start_ms_{0};
    uint64_t window_start_ms_{0};
    uint32_t window_frames_{0};
    float hz_{0.0f};
    imu_frame_t last_frame_{};
    bool have_frame_{false};
    bool fresh_sample_{false};
};

#endif
