SUMMARY = "Superseded NILRT kernel cleanup opkg hook"
DESCRIPTION = "opkg post_invoke hook that removes superseded kernel images and their auto-installed modules after each transaction."
HOMEPAGE = "https://github.com/ni/meta-nilrt"
BUGTRACKER = "https://github.com/ni/meta-nilrt/issues"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

# The kernel used to ship this hook as its own subpackage, so older installs
# have it at the kernel's version. The epoch makes this recipe's version newer,
# so those installs upgrade to it.
PE = "1"
PV = "1.0"

PACKAGE_ARCH = "${MACHINE_ARCH}"

SRC_URI:append:x64 = " file://kernel-autoremove.sh"
SRC_URI:append:xilinx-zynq = " file://kernel-autoremove-arm.sh"

S = "${UNPACKDIR}"

# The hook runs its removal in a setsid worker so opkg's post_invoke timeout
# cannot interrupt it.
RDEPENDS:${PN} = "util-linux-setsid"
# The ARM hook reads the FIT description with fdtget, which ships in dtc.
RDEPENDS:${PN}:append:xilinx-zynq = " dtc"

do_install:x64() {
	install -d ${D}${sysconfdir}/opkg/post_invoke.d
	sed -e 's|@KERNEL_IMAGEDEST@|${KERNEL_IMAGEDEST}|g' \
	    -e 's|@KERNEL_IMAGETYPE@|${KERNEL_IMAGETYPE}|g' \
	    -e 's|@KERNEL_IMAGETYPE_LOWER@|${KERNEL_IMAGETYPE_LOWER}|g' \
	    ${UNPACKDIR}/kernel-autoremove.sh > ${D}${sysconfdir}/opkg/post_invoke.d/kernel-autoremove
	chmod 0755 ${D}${sysconfdir}/opkg/post_invoke.d/kernel-autoremove
}

# ARM32 has no kernel-image-bzimage; the hook keys off the ITB version and the
# kernel-<kver> packages instead (see the script).
do_install:xilinx-zynq() {
	install -d ${D}${sysconfdir}/opkg/post_invoke.d
	install -m 0755 ${UNPACKDIR}/kernel-autoremove-arm.sh ${D}${sysconfdir}/opkg/post_invoke.d/kernel-autoremove
}

pkg_postinst_ontarget:${PN} () {
	${NILRT_CONTAINER_MARKER}
}
