DESCRIPTION = "NI Linux RT safemode initramfs"

require includes/nilrt-image-base.inc

# It is inappropriate for an initramfs to install external opkg feed confs.
ROOTFS_POSTPROCESS_COMMAND:remove = "install_additional_feeds;"


require includes/nilrt-proprietary.inc

# The NI proprietary packages are prebuilt and come from NI feeds, so there is
# no pkgdata for them and vex cannot map them to a recipe. Skip the rootfs VEX
# manifest of this image; the per-recipe VEX data is unaffected. This is not in
# nilrt-proprietary.inc, which is also parsed as Python to list the packages.
ROOTFS_POSTUNINSTALL_COMMAND:remove = "vex_write_rootfs_manifest"


PV = "${DISTRO_VERSION}"


# ARM safemode kernel does not come from virtual/kernel. So the
# KERNELDEPMODDEPEND definition provided by the OE image class needs to be
# overridden here to refer to our safemode-specific kernel provider.
KERNELDEPMODDEPEND:xilinx-zynq = "linux-nilrt-arm-safemode:do_packagedata"

IMAGE_INSTALL += "\
	packagegroup-ni-safemode \
"

IMAGE_FEATURES += "allow-setting-blank-passwords"

IMAGE_INSTALL:append:x64 = " packagegroup-ni-wifi "

IMAGE_INSTALL_NODEPS += "\
	${NI_PROPRIETARY_COMMON_PACKAGES} \
	${NI_PROPRIETARY_SAFEMODE_PACKAGES} \
"

BAD_RECOMMENDATIONS:append:pn-${PN} = " shared-mime-info *-lic util-linux-lastlog2 util-linux-lslogins"

IMAGE_LINGUAS:remove = "ja-jp.windows-31j zh-cn.cp936"

PACKAGE_WRITE_DEPS:append = " ${@bb.utils.contains('DISTRO_FEATURES','systemd','systemd-systemctl-native','',d)}"
DEPENDS:append = " ${@bb.utils.contains('DISTRO_FEATURES','systemd','systemd-systemctl-native','',d)}"

# Do not allow python to be installed into safemode ramdisk due to size
PACKAGE_EXCLUDE += "python-core python3-core"

# Remove tzdata from the safemode ramdisk to save space.
IMAGE_INSTALL:remove = "packagegroup-ni-tzdata"

PACKAGE_EXCLUDE += "rauc-mark-good"

bootimg_fixup () {
	# Empty out /boot. The kernel and grub are added to the exterior
	# image and not this ramdisk container.
	rm -rf "${IMAGE_ROOTFS}/boot"

	# Set up mount points.
	mkdir -p "${IMAGE_ROOTFS}/boot"
	mkdir -p "${IMAGE_ROOTFS}/etc/natinst/share"
	mkdir -p "${IMAGE_ROOTFS}/mnt/userfs"

	# Add safemode marker
	echo "safemode" > "${IMAGE_ROOTFS}/etc/natinst/safemode"

	# opkg cleanup
	opkg -o ${IMAGE_ROOTFS} -f ${IPKGCONF_TARGET} clean
	rm -rf "${IMAGE_ROOTFS}/var/lib/opkg/lists"
}

USERFS_MOUNT_OPTIONS = "${@bb.utils.contains('INIT_MANAGER', 'systemd', 'defaults,noauto,nofail', 'defaults', d)}"

bootimg_fixup_x64 () {
	echo "LABEL=nibootfs /boot ext4 sync 0 0" >> "${IMAGE_ROOTFS}/etc/fstab"
	echo "LABEL=niconfig /etc/natinst/share ext4 sync 0 0" >> "${IMAGE_ROOTFS}/etc/fstab"
	echo "LABEL=nirootfs /mnt/userfs ext4 ${USERFS_MOUNT_OPTIONS} 0 0" >> "${IMAGE_ROOTFS}/etc/fstab"
}

bootimg_fixup_arm () {
	echo "ubi1:rootfs /mnt/userfs ubifs ${USERFS_MOUNT_OPTIONS} 0 0" >> "${IMAGE_ROOTFS}/etc/fstab"
}

IMAGE_PREPROCESS_COMMAND += " bootimg_fixup; "
IMAGE_PREPROCESS_COMMAND:append:x64 = " bootimg_fixup_x64; "
IMAGE_PREPROCESS_COMMAND:append:xilinx-zynq = " bootimg_fixup_arm; "


# We always want package-management support in this image, fail if not enabled
do_image_build_test() {
	if ! echo ${IMAGE_FEATURES} | grep -q "package-management"; then
		exit 1
	fi
}

addtask image_build_test before do_rootfs


IMAGE_FSTYPES = "cpio.xz"
IMAGE_NAME_SUFFIX = ""
# Use level 9 as the default for x64.
XZ_COMPRESSION_LEVEL = "-e -9"
# NOTE: xz compression level 9 requires a 64 MB dictionary size in RAM during
# decompression. On ARM targets with 256 MB RAM, level 9 has been confirmed to
# trigger OOM panics during early boot. Level 6 only requires an 8 MB
# dictionary, which seems like a good trade-off between compression and RAM
# usage on ARM.
XZ_COMPRESSION_LEVEL:xilinx-zynq = "-e -6"
XZ_INTEGRITY_CHECK = "crc32"
