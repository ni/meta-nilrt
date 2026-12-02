FILESEXTRAPATHS:prepend := "${THISDIR}/files:"
INITSCRIPT_PARAMS = "start 01 3 4 5 . stop 80 0 1 2 6 ."

inherit systemd

SRC_URI += "file://networking.service"
SYSTEMD_SERVICE:${PN} = "${@bb.utils.contains('INIT_MANAGER', 'systemd', 'networking.service', '', d)}"

do_install:append () {
	if ${@bb.utils.contains('INIT_MANAGER', 'systemd', 'true', 'false', d)}; then
		install -d ${D}${systemd_system_unitdir}
		install -m 0644 ${UNPACKDIR}/networking.service ${D}${systemd_system_unitdir}/
	fi
}

# Preserve the script called by networking.service after systemd.bbclass cleanup.
do_install[postfuncs] += "${@bb.utils.contains('INIT_MANAGER', 'systemd', 'install_networking_script', '', d)}"

install_networking_script () {
	install -d ${D}${sysconfdir}/init.d
	install -m 0755 ${UNPACKDIR}/init ${D}${sysconfdir}/init.d/networking
}
