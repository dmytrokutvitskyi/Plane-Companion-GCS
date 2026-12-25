#include "ipc.hpp"
#include "runtime.hpp"
#include "slot_manager.hpp"
#include "unique_fd.hpp"
#include "verifier.hpp"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

int ipc_healthcheck(const char* path, int timeout_ms) {
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        UniqueFd fd(socket(AF_UNIX, SOCK_SEQPACKET, 0));
        sockaddr_un addr{};
        if (!fd) {
            return -1;
        }
        addr.sun_family = AF_UNIX;
        copy_cstr(addr.sun_path, sizeof(addr.sun_path), path);
        if (connect(fd.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
            IpcMsg req{};
            IpcMsg resp{};
            req.magic = kIpcMagic;
            req.type = static_cast<uint16_t>(IpcType::HealthReq);
            if (send(fd.get(), &req, sizeof(req), 0) == static_cast<ssize_t>(sizeof(req)) &&
                recv(fd.get(), &resp, sizeof(resp), 0) == static_cast<ssize_t>(sizeof(resp)) &&
                resp.magic == kIpcMagic && resp.type == static_cast<uint16_t>(IpcType::HealthAck)) {
                return 0;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return -1;
}

void ipc_notify(const char* path, IpcType type) {
    UniqueFd fd(socket(AF_UNIX, SOCK_SEQPACKET, 0));
    sockaddr_un addr{};
    IpcMsg req{};

    if (!fd || path == nullptr) {
        return;
    }
    addr.sun_family = AF_UNIX;
    copy_cstr(addr.sun_path, sizeof(addr.sun_path), path);
    if (connect(fd.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        return;
    }
    req.magic = kIpcMagic;
    req.type = static_cast<uint16_t>(type);
    if (send(fd.get(), &req, sizeof(req), 0) != static_cast<ssize_t>(sizeof(req))) {
        return;
    }
    IpcMsg resp{};
    if (recv(fd.get(), &resp, sizeof(resp), 0) != static_cast<ssize_t>(sizeof(resp))) {
        return;
    }
}

pid_t start_companion(const std::string& bin) {
    pid_t pid = fork();
    if (pid == 0) {
        execl(bin.c_str(), bin.c_str(), static_cast<char*>(nullptr));
        _exit(127);
    }
    return pid;
}

void stop_pid(pid_t pid) {
    int status = 0;
    if (pid <= 0) {
        return;
    }
    kill(pid, SIGTERM);
    waitpid(pid, &status, 0);
}

void terminate_running_companion() {
    char pid_path[256];
    FILE* pidf = nullptr;
    int oldpid = 0;
    int i = 0;

    std::snprintf(pid_path, sizeof(pid_path), "%s/companiond.pid",
                  env_or("COMPANION_RUN", "/tmp/companion-run"));
    pidf = std::fopen(pid_path, "r");
    if (pidf == nullptr) {
        return;
    }
    if (std::fscanf(pidf, "%d", &oldpid) == 1 && oldpid > 1) {
        kill(oldpid, SIGTERM);
        for (i = 0; i < 50; ++i) {
            if (kill(oldpid, 0) != 0) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        if (kill(oldpid, 0) == 0) {
            kill(oldpid, SIGKILL);
        }
    }
    std::fclose(pidf);
}

bool tar_member_safe(const std::string& name) {
    if (name.empty() || name[0] == '/') {
        return false;
    }
    if (name == ".." || name.rfind("../", 0) == 0 || name.find("/../") != std::string::npos ||
        (name.size() >= 3 && name.compare(name.size() - 3, 3, "/..") == 0)) {
        return false;
    }
    return true;
}

bool payload_members_safe(const std::string& payload) {
    int pipefd[2];
    pid_t pid = 0;
    int status = 0;
    std::string listing;
    char buf[512];

    if (pipe(pipefd) != 0) {
        return false;
    }
    pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return false;
    }
    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);
        execlp("tar", "tar", "-tf", payload.c_str(), static_cast<char*>(nullptr));
        _exit(127);
    }
    close(pipefd[1]);
    for (;;) {
        ssize_t n = read(pipefd[0], buf, sizeof(buf));
        if (n < 0) {
            close(pipefd[0]);
            waitpid(pid, &status, 0);
            return false;
        }
        if (n == 0) {
            break;
        }
        listing.append(buf, static_cast<size_t>(n));
    }
    close(pipefd[0]);
    if (waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return false;
    }
    size_t start = 0;
    while (start < listing.size()) {
        size_t end = listing.find('\n', start);
        if (end == std::string::npos) {
            end = listing.size();
        }
        if (end > start && !tar_member_safe(listing.substr(start, end - start))) {
            return false;
        }
        start = end + 1u;
    }
    return !listing.empty();
}

bool unpack_payload(const std::string& payload, const std::string& dest) {
    pid_t pid = fork();
    int status = 0;

    if (pid < 0) {
        return false;
    }
    if (pid == 0) {
        execlp("tar", "tar", "-xf", payload.c_str(), "-C", dest.c_str(),
               static_cast<char*>(nullptr));
        _exit(127);
    }
    if (waitpid(pid, &status, 0) < 0) {
        return false;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

} // namespace

int main(int argc, char** argv) {
    const char* root = env_or("COMPANION_ROOT", "/tmp/companion-root");
    const char* ipc = env_or("COMPANION_IPC", "/tmp/companion-run/ipc.sock");
    const char* pubkey = env_or("COMPANION_OTA_PUB", "certs/ota_pub.pem");
    unsigned char digest[32];

    if (argc < 2) {
        std::fprintf(stderr, "usage: otad <bundle-dir>\n");
        return 2;
    }
    std::string bundle = argv[1];
    std::string payload = bundle + "/payload.tar";
    std::string sha_path = bundle + "/payload.sha256";
    std::string sig_path = bundle + "/payload.sig";

    SlotManager slots(root);
    if (!slots.init_layout()) {
        return 1;
    }
    if (!sha256_file(payload, digest) || !hex_equal_sha256(sha_path, digest) ||
        !ed25519_verify_file(pubkey, sig_path, digest) || !payload_members_safe(payload)) {
        std::fprintf(stderr, "bundle rejected\n");
        return 1;
    }

    std::string previous = slots.active_slot();
    std::string next = slots.inactive_slot();
    std::string dest = slots.slot_path(next);
    fs::remove_all(dest);
    fs::create_directories(dest);
    if (!unpack_payload(payload, dest)) {
        std::fprintf(stderr, "unpack failed\n");
        return 1;
    }

    std::string new_bin = dest + "/companiond";
    std::string old_bin = slots.slot_path(previous) + "/companiond";
    if (!fs::exists(new_bin)) {
        std::fprintf(stderr, "unpack failed\n");
        return 1;
    }
    chmod(new_bin.c_str(), 0755);

    ipc_notify(ipc, IpcType::EnterOta);
    slots.write_bootenv(previous, next);
    slots.switch_to(next);

    terminate_running_companion();
    pid_t pid = start_companion(new_bin);
    if (pid <= 0 || ipc_healthcheck(ipc, kIpcHealthTimeoutMs) != 0) {
        std::fprintf(stderr, "healthcheck failed, rolling back\n");
        stop_pid(pid);
        slots.switch_to(previous);
        if (fs::exists(old_bin)) {
            start_companion(old_bin);
        }
        ipc_notify(ipc, IpcType::LeaveOta);
        return 1;
    }
    ipc_notify(ipc, IpcType::LeaveOta);
    std::fprintf(stderr, "update committed to slot %s\n", next.c_str());
    return 0;
}
