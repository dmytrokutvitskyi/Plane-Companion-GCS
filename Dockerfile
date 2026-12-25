FROM debian:bookworm-slim

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    clang \
    clang-format \
    clang-tidy \
    libclang-rt-14-dev \
    llvm \
    cmake \
    cppcheck \
    g++ \
    gcc-aarch64-linux-gnu \
    g++-aarch64-linux-gnu \
    git \
    googletest \
    libgtest-dev \
    libmosquitto-dev \
    libprotobuf-dev \
    libssl-dev \
    libsystemd-dev \
    ninja-build \
    pkg-config \
    protobuf-compiler \
    python3 \
    python3-pip \
    python3-pytest \
    socat \
    can-utils \
    curl \
    iproute2 \
    mosquitto \
    mosquitto-clients \
    openssl \
    gdb \
    gdb-multiarch \
    gcc-arm-none-eabi \
    libnewlib-arm-none-eabi \
    qemu-system-arm \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
CMD ["bash"]
