FILESEXTRAPATHS:prepend := "${THISDIR}/${BPN}:"

SRC_URI += " \
	file://lxdm-pam-nilrt \
	file://0001-fail-closed-on-pam-session-error.patch \
"

RDEPENDS:${PN} += "xfce4-session ${@bb.utils.contains('DISTRO_FEATURES', 'pam', 'libpam-runtime pam-plugin-env pam-plugin-limits pam-plugin-nologin', '', d)}"

do_install:append() {
	sed -i -e 's|^# session=.*|session=${bindir}/startxfce4|' \
		-e 's|^# *autologin=.*|autologin=lvuser|' \
		-e 's|^skip_password=.*|skip_password=0|' \
		-e 's|^disable=0|disable=1|' \
		${D}${sysconfdir}/lxdm/lxdm.conf
	if ${@bb.utils.contains('DISTRO_FEATURES', 'pam', 'true', 'false', d)}; then
		install -m 0644 ${UNPACKDIR}/lxdm-pam-nilrt ${D}${sysconfdir}/pam.d/lxdm
	fi
}

