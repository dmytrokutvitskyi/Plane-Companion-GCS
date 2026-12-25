#include "ipc_server.hpp"
#include "runtime.hpp"
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

bool IpcServer::open(const char* path) {
    UniqueFd sock(socket(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0));
    sockaddr_un addr{};

    if (!sock || path == nullptr) {
        return false;
    }
    unlink(path);
    addr.sun_family = AF_UNIX;
    copy_cstr(addr.sun_path, sizeof(addr.sun_path), path);
    if (bind(sock.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        return false;
    }
    chmod(path, 0660);
    if (listen(sock.get(), 4) < 0) {
        return false;
    }
    listen_fd_ = static_cast<UniqueFd&&>(sock);
    return true;
}

bool IpcServer::accept_client() {
    int fd = accept4(listen_fd_.get(), nullptr, nullptr, SOCK_NONBLOCK);
    if (fd < 0) {
        return false;
    }
    client_fd_.reset(fd);
    return true;
}

ssize_t IpcServer::recv_msg(IpcMsg* msg) {
    if (!client_fd_ || msg == nullptr) {
        return -1;
    }
    return recv(client_fd_.get(), msg, sizeof(*msg), 0);
}

bool IpcServer::send_msg(const IpcMsg& msg) {
    if (!client_fd_) {
        return false;
    }
    return send(client_fd_.get(), &msg, sizeof(msg), 0) == static_cast<ssize_t>(sizeof(msg));
}

void IpcServer::close_client() {
    client_fd_.reset();
}

void IpcServer::close_all(const char* path) {
    client_fd_.reset();
    listen_fd_.reset();
    if (path != nullptr) {
        unlink(path);
    }
}
