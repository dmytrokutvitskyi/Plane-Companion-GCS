SUMMARY = "QEMU arm64 companion image"
LICENSE = "MIT"

inherit core-image

IMAGE_INSTALL = "packagegroup-core-boot companiond otad rauc mosquitto can-utils python3"
IMAGE_FEATURES += "ssh-server-openssh"
