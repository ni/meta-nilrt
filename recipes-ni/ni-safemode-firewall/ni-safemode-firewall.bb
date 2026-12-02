SUMMARY = "NI Linux RT safemode static nftables firewall"
DESCRIPTION = "Default-deny nftables ruleset and startup script that \
permit only the minimal set of services expected while a target is in \
safemode. Uses the nft userspace tool only (no daemon, no Python), so it \
is suitable for the size-constrained safemode initramfs."
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"
SECTION = "base"

S = "${UNPACKDIR}"

SRC_URI = "\
	file://ni-safemode-firewall \
	file://ni-safemode-firewall.service \
	file://safemode.nft \
"

FILES:${PN} = "\
	${sysconfdir}/init.d/ni-safemode-firewall \
	${sysconfdir}/nftables/safemode.nft \
"

RDEPENDS:${PN} += "nftables"

INITSCRIPT_NAME = "ni-safemode-firewall"
INITSCRIPT_PARAMS = "start 39 S ."
SYSTEMD_SERVICE:${PN} = "${@bb.utils.contains('INIT_MANAGER', 'systemd', 'ni-safemode-firewall.service', '', d)}"

inherit update-rc.d systemd

do_install () {
	install -d ${D}${sysconfdir}/init.d
	install -d ${D}${sysconfdir}/nftables
	install -m 0755 ${S}/ni-safemode-firewall ${D}${sysconfdir}/init.d
	install -m 0644 ${S}/safemode.nft         ${D}${sysconfdir}/nftables

	if ${@bb.utils.contains('INIT_MANAGER', 'systemd', 'true', 'false', d)}; then
		install -d ${D}${systemd_system_unitdir}
		install -m 0644 ${S}/ni-safemode-firewall.service ${D}${systemd_system_unitdir}/
	fi
}

# Preserve the script entry point after systemd.bbclass cleanup.
do_install[postfuncs] += "${@bb.utils.contains('INIT_MANAGER', 'systemd', 'install_safemode_firewall_compat', '', d)}"

install_safemode_firewall_compat () {
	install -d ${D}${sysconfdir}/init.d
	install -m 0755 ${S}/ni-safemode-firewall ${D}${sysconfdir}/init.d/
}
