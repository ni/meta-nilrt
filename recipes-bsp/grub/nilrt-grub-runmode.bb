SUMMARY = "nilrt runmode grub configuration"
DESCRIPTION = "nilrt distro-specific runmode boot files"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"
SECTION = "base"
S = "${UNPACKDIR}"

FILESEXTRAPATHS:prepend := "${THISDIR}/grub:"

SRC_URI += " \
    file://grub-runmode-bootimage.cfg \
    file://grub.d \
    file://05-ni-reseal-luks \
"

FILES:${PN}     += "/boot/runmode/bootimage.cfg /boot/runmode/bootimage.cfg.d/*.cfg /boot/runmode/cpu-mitigations.cfg.disable"
CONFFILES:${PN} += "/boot/runmode/bootimage.cfg /boot/runmode/bootimage.cfg.d/*.cfg /boot/runmode/cpu-mitigations.cfg.disable"
FILES:${PN}     += "${sysconfdir}/opkg/post_invoke.d/05-ni-reseal-luks"

do_install () {
	install -d ${D}/boot/runmode
	install -m 0644 ${UNPACKDIR}/grub-runmode-bootimage.cfg ${D}/boot/runmode/bootimage.cfg
	# CPU vulnerability mitigations are enabled by default. Removing the
	# '.disable' suffix from this file disables them.
	install -m 0600 ${UNPACKDIR}/grub.d/cpu-mitigations.cfg ${D}/boot/runmode/cpu-mitigations.cfg.disable
	install -D -m 0755 ${UNPACKDIR}/05-ni-reseal-luks ${D}${sysconfdir}/opkg/post_invoke.d/05-ni-reseal-luks
}

# Mark boot-artifact changes for resealing after all package scripts in this
# opkg transaction have completed.
pkg_postinst:${PN} () {
	[ -n "$D" ] && exit 0
	touch /var/lib/ni-reseal-luks-pending
}
