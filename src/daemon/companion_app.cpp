#include "companion_app.hpp"
#include "boot_slot.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <errno.h>
#include <fstream>
#include <signal.h>
#include <string>
#include <sys/epoll.h>
#include <sys/stat.h>
#include <sys/timerfd.h>
#include <unistd.h>
#if defined(COMPANION_HAVE_SYSTEMD)
#include <systemd/sd-daemon.h>
#include <systemd/sd-journal.h>
#endif

namespace {

volatile sig_atomic_t g_stop = 0;

void on_signal(int) {
    g_stop = 1;
}

void log_line(const char* msg) {
#if defined(COMPANION_HAVE_SYSTEMD)
    sd_journal_print(LOG_INFO, "%s", msg);
#endif
    std::fprintf(stderr, "%s\n", msg);
}

} // namespace

void CompanionApp::write_pidfile() const {
    char path[kPathMax];
    FILE* pidf = nullptr;

    std::snprintf(path, sizeof(path), "%s/companiond.pid", run_dir_);
    pidf = std::fopen(path, "w");
    if (pidf != nullptr) {
        std::fprintf(pidf, "%d\n", static_cast<int>(getpid()));
        std::fclose(pidf);
    }
}

int CompanionApp::run() {
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    if (!setup()) {
        shutdown();
        return 1;
    }
    loop();
    shutdown();
    return 0;
}

bool CompanionApp::setup() {
    const char* mqtt_host = env_or("COMPANION_MQTT_HOST", "127.0.0.1");
    int mqtt_port = std::atoi(env_or("COMPANION_MQTT_PORT", "8883"));
    itimerspec spec{};

    uart_path_ = env_or("COMPANION_UART", "/tmp/ttyIMU-companion");
    can_iface_ = env_or("COMPANION_CAN", "vcan0");
    ipc_path_ = env_or("COMPANION_IPC", "/tmp/companion-run/ipc.sock");
    run_dir_ = env_or("COMPANION_RUN", "/tmp/companion-run");
    spi_path_ = env_or("COMPANION_SPI", "sim:/tmp/companion-run/spi.sock");
    i2c_path_ = env_or("COMPANION_I2C", "sim:/tmp/companion-run/i2c.sock");
    load_boot_slot();
    mqtt_enable_ = std::strcmp(env_or("COMPANION_MQTT", "1"), "0") != 0;
    iio_ = IioReader(env_or("COMPANION_IIO", ""));

    mkdir(run_dir_, 0755);
    write_pidfile();
    imu_parser_init(&parser_);

    uart_.open(uart_path_);
    can_.open(can_iface_);
    open_buses();
    if (!ipc_.open(ipc_path_)) {
        log_line("failed to open IPC or timer");
        return false;
    }

    timer_fd_.reset(timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC));
    if (!timer_fd_) {
        log_line("failed to open IPC or timer");
        return false;
    }
    spec.it_interval.tv_nsec = 20000000;
    spec.it_value.tv_nsec = 20000000;
    timerfd_settime(timer_fd_.get(), 0, &spec, nullptr);

    epoll_fd_.reset(epoll_create1(EPOLL_CLOEXEC));
    if (!epoll_fd_) {
        log_line("failed to open IPC or timer");
        return false;
    }
    add_fd(uart_.fd());
    add_fd(can_.fd());
    add_fd(ipc_.listen_fd());
    add_fd(timer_fd_.get());

    if (mqtt_enable_) {
        mqtt_.start(mqtt_host, mqtt_port, env_or("COMPANION_CA", ""), env_or("COMPANION_CERT", ""),
                    env_or("COMPANION_KEY", ""));
    }

#if defined(COMPANION_HAVE_SYSTEMD)
    sd_notify(0, "READY=1");
#endif
    log_line("companiond started");
    start_ms_ = monotonic_ms();
    window_start_ms_ = start_ms_;
    return true;
}

void CompanionApp::add_fd(int fd) {
    epoll_event ev{};
    if (fd < 0 || !epoll_fd_) {
        return;
    }
    ev.events = EPOLLIN;
    ev.data.fd = fd;
    epoll_ctl(epoll_fd_.get(), EPOLL_CTL_ADD, fd, &ev);
}

void CompanionApp::drop_fd(int fd) {
    if (fd < 0 || !epoll_fd_) {
        return;
    }
    epoll_ctl(epoll_fd_.get(), EPOLL_CTL_DEL, fd, nullptr);
}

void CompanionApp::handle_uart() {
    uint8_t buf[256];
    int n = 0;
    while ((n = uart_.read_into(buf, sizeof(buf))) > 0) {
        imu_parser_feed(&parser_, buf, static_cast<size_t>(n));
        drain_parser(monotonic_ms());
    }
}

void CompanionApp::handle_can() {
    uint8_t payload[IMU_FRAME_SIZE];
    int n = 0;
    while ((n = can_.read_payload(payload, IMU_FRAME_SIZE)) > 0) {
        if (n == static_cast<int>(IMU_FRAME_SIZE)) {
            imu_parser_feed(&parser_, payload, IMU_FRAME_SIZE);
        }
    }
}

void CompanionApp::handle_ipc_listen() {
    if (ipc_.client_fd() >= 0) {
        drop_fd(ipc_.client_fd());
    }
    if (!ipc_.accept_client()) {
        return;
    }
    add_fd(ipc_.client_fd());
}

void CompanionApp::handle_ipc_client() {
    IpcMsg req{};
    IpcMsg resp{};
    uint64_t now = monotonic_ms();
    ssize_t n = ipc_.recv_msg(&req);

    if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
        return;
    }
    if (n <= 0) {
        drop_fd(ipc_.client_fd());
        ipc_.close_client();
        return;
    }
    if (n != static_cast<ssize_t>(sizeof(req)) || req.magic != kIpcMagic) {
        return;
    }
    fill_status(&resp, now);
    resp.seq = req.seq;
    if (req.type == static_cast<uint16_t>(IpcType::HealthReq)) {
        resp.type = static_cast<uint16_t>(IpcType::HealthAck);
    } else if (req.type == static_cast<uint16_t>(IpcType::GetStatus)) {
        resp.type = static_cast<uint16_t>(IpcType::Status);
    } else if (req.type == static_cast<uint16_t>(IpcType::EnterOta)) {
        state_.enter_ota();
        resp.type = static_cast<uint16_t>(IpcType::HealthAck);
    } else if (req.type == static_cast<uint16_t>(IpcType::LeaveOta)) {
        state_.leave_ota(now);
        resp.type = static_cast<uint16_t>(IpcType::HealthAck);
    } else {
        return;
    }
    ipc_.send_msg(resp);
}

void CompanionApp::accept_frame(const imu_frame_t& frame, uint64_t now_ms) {
    state_.on_valid_frame(now_ms);
    last_frame_ = frame;
    have_frame_ = true;
    fresh_sample_ = true;
    window_frames_ += 1u;
}

void CompanionApp::drain_parser(uint64_t now_ms) {
    imu_frame_t frame{};
    int rc = 0;
    while ((rc = imu_parser_next(&parser_, &frame)) != 0) {
        if (rc > 0) {
            accept_frame(frame, now_ms);
        }
    }
}

void CompanionApp::sample_iio(uint64_t now_ms) {
    imu_frame_t frame{};
    if (iio_.read_sample(&frame)) {
        accept_frame(frame, now_ms);
    }
}

void CompanionApp::open_buses() {
    if (!imu_spi_.ready() && !imu_spi_.open(spi_path_)) {
        spi_ok_ = false;
    }
    if (!baro_.ready() && !baro_.open(i2c_path_)) {
        baro_ok_ = false;
    }
}

void CompanionApp::sample_buses() {
    open_buses();
    spi_ok_ = imu_spi_.ready() && imu_spi_.read(&spi_sample_);
    if (!spi_ok_) {
        imu_spi_.close();
    }
    baro_ok_ = baro_.ready() && baro_.read(&baro_sample_);
    if (!baro_ok_) {
        baro_.close();
    }
}

void CompanionApp::load_boot_slot() {
    std::ifstream in("/proc/cmdline");
    std::string cmdline;
    const char* env_slot = std::getenv("COMPANION_SLOT");
    if (in) {
        std::getline(in, cmdline);
    }
    copy_cstr(slot_buf_, sizeof(slot_buf_), boot_slot_resolve(env_slot, cmdline.c_str()));
    slot_ = slot_buf_;
}

void CompanionApp::fill_status(IpcMsg* msg, uint64_t now_ms) const {
    *msg = IpcMsg{};
    msg->magic = kIpcMagic;
    msg->type = static_cast<uint16_t>(IpcType::Status);
    copy_cstr(msg->state, sizeof(msg->state), state_name(state_.state()));
    msg->crc_errors = parser_.stats.crc_errors;
    msg->dropped_frames = parser_.stats.dropped_bytes;
    msg->uptime_s = static_cast<uint32_t>((now_ms - start_ms_) / 1000u);
    copy_cstr(msg->slot, sizeof(msg->slot), slot_);
    msg->hz = hz_;
}

TelemetrySample CompanionApp::make_sample(uint64_t now_ms) const {
    TelemetrySample sample{};
    sample.frame = last_frame_;
    sample.state = state_.state();
    sample.crc_errors = parser_.stats.crc_errors;
    sample.dropped_frames = parser_.stats.dropped_bytes;
    sample.uptime_s = static_cast<uint32_t>((now_ms - start_ms_) / 1000u);
    copy_cstr(sample.slot, sizeof(sample.slot), slot_);
    sample.hz = hz_;
    sample.pressure_pa = baro_sample_.pressure_pa;
    sample.baro_altitude_m = baro_sample_.altitude_m;
    sample.baro_temp_c = baro_sample_.temperature_c;
    sample.spi_whoami = imu_spi_.whoami();
    sample.baro_ok = baro_ok_;
    sample.spi_ok = spi_ok_;
    return sample;
}

void CompanionApp::publish(uint64_t now_ms) {
    TelemetrySample sample = make_sample(now_ms);
    TelemetrySample queued{};

    if (!mqtt_enable_) {
        return;
    }
    mqtt_.poll();
    if (!have_frame_) {
        return;
    }
    if (fresh_sample_) {
        if (mqtt_.publish_sample(sample) != 0) {
            ring_.push(sample);
        } else {
            while (ring_.pop(&queued)) {
                if (mqtt_.publish_sample(queued) != 0) {
                    ring_.push(queued);
                    break;
                }
            }
        }
        fresh_sample_ = false;
    }
    mqtt_.publish_status(sample);
}

void CompanionApp::loop() {
    while (!g_stop) {
        epoll_event events[8];
        int n = epoll_wait(epoll_fd_.get(), events, 8, 200);
        uint64_t now = monotonic_ms();
        uint64_t expirations = 0;

        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        for (int i = 0; i < n; ++i) {
            int fd = events[i].data.fd;
            if (fd == uart_.fd()) {
                handle_uart();
            } else if (fd == can_.fd()) {
                handle_can();
            } else if (fd == ipc_.listen_fd()) {
                handle_ipc_listen();
            } else if (fd == ipc_.client_fd()) {
                handle_ipc_client();
            } else if (fd == timer_fd_.get()) {
                ssize_t nread = read(timer_fd_.get(), &expirations, sizeof(expirations));
                if (nread < 0 && errno != EINTR && errno != EAGAIN) {
                    break;
                }
            }
        }

        drain_parser(now);
        sample_iio(now);
        sample_buses();
        state_.on_tick(now);
        if (now - window_start_ms_ >= 1000u) {
            hz_ = static_cast<float>(window_frames_) * 1000.0f /
                  static_cast<float>(now - window_start_ms_);
            window_frames_ = 0;
            window_start_ms_ = now;
        }
        publish(now);
#if defined(COMPANION_HAVE_SYSTEMD)
        sd_notify(0, "WATCHDOG=1");
#endif
    }
}

void CompanionApp::shutdown() {
    mqtt_.stop();
    ipc_.close_all(ipc_path_);
}
