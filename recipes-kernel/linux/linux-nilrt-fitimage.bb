SUMMARY = "The Linux kernel as a FIT image (optionally with initramfs) for NILRT"
SECTION = "kernel"

# If an initramfs is included in the FIT image more licenses apply.
# But also the kernel uses more than one license (see Documentation/process/license-rules.rst)
LICENSE = "GPL-2.0-with-Linux-syscall-note"
LIC_FILES_CHKSUM = "file://${COREBASE}/meta/files/common-licenses/GPL-2.0-with-Linux-syscall-note;md5=0bad96c422c41c3a94009dcfe1bff992"

inherit linux-kernel-base kernel-fit-image

# Above the r0.<n> revisions built before, so devices with them upgrade. Local
# builds got r0.1 while the published feed already had r0.125.
PR = "r1"

# Set the version of this recipe to the version of the included kernel
# (without taking the long way around via PV)
PKGV = "${@get_kernelversion_file("${STAGING_KERNEL_BUILDDIR}")}"

FIT_DESC = "Kernel fitImage for ${DISTRO_NAME}/${PKGV}/${MACHINE}"

DEPENDS += "u-boot"

# Install the runmode ITB to the temporary boot/runmode/ location first, and
# move it to boot/ in the postinst, so u-boot never sees a partially-installed
# kernel. Same flow as the BSI install, see nilrt-base-system-image.postinst.
RUNMODE_TMP_ITB = "${KERNEL_IMAGEDEST}/runmode/linux_runmode.itb"
RUNMODE_ITB = "${KERNEL_IMAGEDEST}/linux_runmode.itb"

do_install() {
    install -d "${D}/${KERNEL_IMAGEDEST}/runmode"
    install -m 0644 "${B}/fitImage" "${D}/${RUNMODE_TMP_ITB}"
}

FILES:${PN} = "${RUNMODE_TMP_ITB}"

pkg_postinst_ontarget:${PN} () {
    if [ -f "/${RUNMODE_TMP_ITB}" ]; then
        mv "/${RUNMODE_TMP_ITB}" "/${RUNMODE_ITB}" || exit 1
        rmdir "/${KERNEL_IMAGEDEST}/runmode" 2>/dev/null || true
    fi
}

pkg_prerm:${PN} () {
    if [ "$1" = "remove" ]; then
        # On a live device the deployed ITB is the only runmode boot image, so
        # refuse to remove it. Containers and offline roots have no boot to lose.
        if [ -z "$D" ] && [ ! -f /etc/natinst/nilrt-container ] && [ -f "/${RUNMODE_ITB}" ]; then
            echo "Error: refusing to remove the only runmode boot image ${RUNMODE_ITB}."
            exit 1
        fi
        rm -f "$D/${RUNMODE_ITB}"
    fi
}

do_prepare_bootscript() {
    # Copy bootscript.txt from u-boot’s deploy dir into our sources
    cp ${DEPLOY_DIR_IMAGE}/bootscript.txt ${UNPACKDIR}/bootscript.txt
}
addtask prepare_bootscript before do_compile after do_configure
