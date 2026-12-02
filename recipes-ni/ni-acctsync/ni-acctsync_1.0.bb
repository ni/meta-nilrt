SUMMARY = "NI account sync setup"
DESCRIPTION = "Synchronizes account information with the shared configuration"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"
LICENSE = "MIT"
SECTION = "base"

SRC_URI = "\
	file://ni-acctsync \
	file://ni-acctsync.service \
"

S = "${UNPACKDIR}"

inherit update-rc.d systemd

INITSCRIPT_NAME = "ni-acctsync"
INITSCRIPT_PARAMS = "start 36 S . stop 11 0 6 ."
SYSTEMD_SERVICE:${PN} = "${@bb.utils.contains('INIT_MANAGER', 'systemd', 'ni-acctsync.service', '', d)}"

do_install () {
	install -d ${D}${sysconfdir}/init.d/
	install -m 0700 ${S}/ni-acctsync ${D}${sysconfdir}/init.d/

	if ${@bb.utils.contains('INIT_MANAGER', 'systemd', 'true', 'false', d)}; then
		install -d ${D}${systemd_system_unitdir}
		install -m 0644 ${S}/ni-acctsync.service ${D}${systemd_system_unitdir}/
	fi
}

# The PAM password hook calls the init script directly.
do_install[postfuncs] += "${@bb.utils.contains('INIT_MANAGER', 'systemd', 'install_acctsync_compat', '', d)}"

install_acctsync_compat () {
	install -d ${D}${sysconfdir}/init.d
	install -m 0700 ${S}/ni-acctsync ${D}${sysconfdir}/init.d/
}
