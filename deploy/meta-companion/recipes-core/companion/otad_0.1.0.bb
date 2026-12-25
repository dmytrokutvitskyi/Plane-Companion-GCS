SUMMARY = "Plane Companion OTA daemon"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

inherit externalsrc cmake systemd pkgconfig

EXTERNALSRC = "${@os.path.abspath(os.path.join('${THISDIR}', '../../../..'))}"
EXTERNALSRC_BUILD = "${WORKDIR}/build"
EXTERNALSRC_SYMLINKS = ""
S = "${EXTERNALSRC}"

DEPENDS = "openssl protobuf protobuf-native abseil-cpp mosquitto systemd pkgconfig-native"

EXTRA_OECMAKE = "-DCOMPANION_BUILD_TESTS=OFF -DCOMPANION_WERROR=ON"

SYSTEMD_SERVICE:${PN} = "otad.service"

do_install:append() {
    install -d ${D}${bindir}
    install -m 0755 ${B}/src/ota/otad ${D}${bindir}/otad
    install -d ${D}${systemd_system_unitdir}
    install -m 0644 ${S}/deploy/otad.service ${D}${systemd_system_unitdir}/otad.service
}

FILES:${PN} += "${bindir}/otad ${systemd_system_unitdir}/otad.service"
