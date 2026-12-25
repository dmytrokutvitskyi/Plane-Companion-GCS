SUMMARY = "Plane Companion daemon"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

inherit externalsrc cmake systemd pkgconfig

EXTERNALSRC = "${@os.path.abspath(os.path.join('${THISDIR}', '../../../..'))}"
EXTERNALSRC_BUILD = "${WORKDIR}/build"
EXTERNALSRC_SYMLINKS = ""
S = "${EXTERNALSRC}"

DEPENDS = "protobuf protobuf-native abseil-cpp mosquitto openssl systemd pkgconfig-native"

EXTRA_OECMAKE = "-DCOMPANION_BUILD_TESTS=OFF -DCOMPANION_WERROR=ON"

SYSTEMD_SERVICE:${PN} = "companiond.service"
SYSTEMD_AUTO_ENABLE = "enable"

do_install:append() {
    install -d ${D}${bindir}
    install -m 0755 ${B}/src/daemon/companiond ${D}${bindir}/companiond
    install -d ${D}${systemd_system_unitdir}
    install -m 0644 ${S}/deploy/companiond.service ${D}${systemd_system_unitdir}/companiond.service
}

FILES:${PN} += "${bindir}/companiond ${systemd_system_unitdir}/companiond.service"
