#ifndef COMPANION_IPC_SERVER_HPP
#define COMPANION_IPC_SERVER_HPP

#include "ipc.hpp"
#include "unique_fd.hpp"
#include <sys/types.h>

class IpcServer {
  public:
    bool open(const char* path);
    int listen_fd() const {
        return listen_fd_.get();
    }
    int client_fd() const {
        return client_fd_.get();
    }
    bool accept_client();
    ssize_t recv_msg(IpcMsg* msg);
    bool send_msg(const IpcMsg& msg);
    void close_client();
    void close_all(const char* path);

  private:
    UniqueFd listen_fd_;
    UniqueFd client_fd_;
};

#endif
