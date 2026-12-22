inherit kernel
require recipes-kernel/linux/linux-yocto.inc

KBRANCH = "nilrt/${NI_RELEASE_VERSION}/${LINUX_VERSION}"
GIT_KERNEL_REPO = "linux.git"

machine_srcrev = "${SRCREV}"

# Subfolder of the same name will be added to FILESEXTRAPATHS and also
# used for nilrt-specific config fragment manipulation during build.
# Provide a unique name for each recipe saved in the same source folder
KBUILD_FRAGMENTS_LOCATION ?= "nilrt"

LINUX_VERSION_EXTENSION = "$([ "${LINUX_KERNEL_TYPE}" != "standard" ] && echo '-${LINUX_KERNEL_TYPE}')"

# Kbuild intentionally clobbers CFLAGS/LDFLAGS for some binaries we ship in nilrt,
# particularly in the tools/ dir (fixdep, genksyms etc), and OE has this insanity check
# to see if binaries were built using the OE-supplied *FLAGS, so skip this sanity check to
# avoid this OE<>Kernel clash (linux-yocto recipe doesn't have this problem because it does
# not ship tools like we do for our 'on target versioning')
INSANE_SKIP += "ldflags"

# The default -hf arm tools don't default to -mfloat-abi=hard, and this
# causes build failures when building the scripts utilities
TOOLCHAIN_OPTIONS:append = " ${@bb.utils.contains('TUNE_FEATURES','callconvention-hard',' -mfloat-abi=hard ','',d)} ${CFLAGS} "

# No need to do debug symbol handling for kernel builds; also the default behavior
# incorrectly splits out some 'kernel-dev' files under /lib/modules/<ver>/build
INHIBIT_PACKAGE_DEBUG_SPLIT = "1"

# The NI kernel build includes on-target versioning tools that
# link against the gcc provided runtime
do_kernel_configme[depends] += "libgcc:do_populate_sysroot"

SRC_URI = "\
	${NILRT_GIT}/${GIT_KERNEL_REPO};protocol=https;branch=${KBRANCH} \
"
# Generically use the *latest* rev from the kernel source branch, if none is
# specified by a recipe.
SRCREV ?= "${AUTOREV}"
PV = "${LINUX_VERSION}+git${SRCPV}"
CVE_VERSION = "${KERNEL_VERSION}+git${SRCPV}"

LIC_FILES_CHKSUM = "file://COPYING;md5=6bc538ed5bd9a7fc9398086aedcd7e46"

# This checks ${PV} == version from kernel sources which our PV/AUTOREV breaks, so skip it.
KERNEL_VERSION_SANITY_SKIP = "1"

FILESEXTRAPATHS:prepend := "${THISDIR}/${KBUILD_FRAGMENTS_LOCATION}:"
KBUILD_DEFCONFIG:x64 = "nati_x86_64_defconfig"
KBUILD_DEFCONFIG:armv7a = "nati_zynq_defconfig"
KCONFIG_MODE = "--alldefconfig"

# autoload if installed
KERNEL_MODULE_AUTOLOAD += "ehci-hcd g_ether xilinx-xadcps"

# i915 video driver module options to disable render and display power saving
# disabling them improves real-time determinism
KERNEL_MODULE_PROBECONF += "i915"
module_conf_i915 = "options i915 enable_dc=0"

# radeon video driver module options to disable (broken) dynamic power management
KERNEL_MODULE_PROBECONF += "radeon"
module_conf_radeon = "options radeon dpm=0"

#create dtb-s fromt dts files for armv7a targets
DEPENDS:append = " rsync-native"

DEPENDS:append:x64 = " elfutils-native"

DEPENDS:append:armv7a = " dtc-native"

RDEPENDS:kernel-dev += "bash binutils gcc gcc-symlinks"

kernel_do_install:append() {
	rm ${D}/${KERNEL_IMAGEDEST}/System.map-${KERNEL_VERSION}
}

do_shared_workdir:append() {
	cp -rf ./* ${STAGING_KERNEL_BUILDDIR}
}

pkg_postinst_ontarget:${KERNEL_PACKAGE_NAME}-base:append:x64 () {
	# The postinst is intended to be run when new kernels are installed
	# in runmode so that uninstalling them works correctly.
	# It does not make sense to run this on safemode. So skip.
	[ -f /etc/natinst/safemode ] && exit 0

	cd "$D/${KERNEL_IMAGEDEST}"

	if [ -f "${KERNEL_IMAGETYPE}" ]; then
		if [ -L "${KERNEL_IMAGETYPE}" ]; then
			# If the current kernel image file (e.g. bzImage) is a symlink check
			# if the kernel version is stored in the 'kernel-versions' file (for uninstall)
			kpath=`readlink -f ${KERNEL_IMAGETYPE} 2>/dev/null`
			if [ -f "$kpath" ]; then
				kimage=`basename $kpath 2>/dev/null`
				if ! grep -xqs "$kimage" kernel-versions; then
					echo "$kimage" >> kernel-versions
				fi
			fi
		else
			# If we have an actual kernel image file (e.g. bzImage) and it's not
			# a symlink then it must be the kernel currently booted; rename it
			# and store its version for uninstall.
			if mv "${KERNEL_IMAGETYPE}" "${KERNEL_IMAGETYPE}-`uname -r`" 2>/dev/null; then
				echo "${KERNEL_IMAGETYPE}-`uname -r`" >> kernel-versions
			else
				echo "WARNING: could not move existing $D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE} file"
			fi
		fi
	fi

	echo "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" >> kernel-versions

	if [ -L "${KERNEL_IMAGETYPE}" -o ! -f "${KERNEL_IMAGETYPE}" ]; then
		ln -f -s "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" "${KERNEL_IMAGETYPE}"
	else
		echo "ERROR: $D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE} file is not a symbolic link"
		echo "ERROR: cannot switch to the new kernel image $D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE}-${KERNEL_VERSION}"
		exit 1
	fi
}

# Refuse to remove any package of a kernel that is in use: the kernel running
# on a live target, or on x64 a kernel the boot link needs. opkg stops the
# transaction at the first prerm that fails, and every package of the release
# (base, image, module and modules meta packages) has this check, so no
# package of the release is removed. Upgrades are not affected.
nilrt_running_kernel_guard () {
if [ "$1" = "remove" ]; then
	if [ -z "$D" ] && [ "`uname -r`" = "${KERNEL_VERSION}" ]; then
		echo "Error: refusing to remove a package of the running kernel ${KERNEL_VERSION}; reboot into another kernel first."
		exit 1
	fi
	${nilrt_boot_link_guard}
fi
}

# ARM32 boots the deployed FIT (linux-nilrt-fitimage), not a boot link.
nilrt_boot_link_guard () {
	:
}

# GRUB boots the image that bzImage points to. Follow the whole link chain.
# Refuse if any path in the chain is this release's image, or if the chain does
# not end at another kernel image: then bzImage is a plain file (the only
# kernel, as in a fresh image), dangling, or unreadable, and no fallback is
# known. Only plain names in the boot directory are followed, as NILRT creates
# them, and the chain must end at a versioned kernel image there.
nilrt_boot_link_guard:x64 () {
	p="$D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE}"
	ok=
	[ -L "$p" ] && ok=1
	n=
	while [ -n "$ok" ] && [ -L "$p" ]; do
		n="$n."
		t=`readlink "$p" 2>/dev/null` || t=
		t=${t#./}
		case "$n" in .........) t= ;; esac
		case "$t" in
		""|*/*) ok= ;;
		*) p="`dirname "$p"`/$t" ;;
		esac
		[ "`basename "$p"`" != "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" ] || ok=
	done
	case "${p##*/}" in "${KERNEL_IMAGETYPE}"-*) ;; *) ok= ;; esac
	if [ -z "$ok" ] || [ ! -f "$p" ]; then
		echo "Error: refusing to remove a package of kernel ${KERNEL_VERSION}; $D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE} selects it, or does not select another kernel image."
		exit 1
	fi
}

pkg_prerm:${KERNEL_PACKAGE_NAME}-base:prepend () {
${nilrt_running_kernel_guard}
}

python nilrt_add_running_kernel_guard() {
    kname = d.getVar('KERNEL_PACKAGE_NAME')
    guard = d.getVar('nilrt_running_kernel_guard', False) + '\n'
    guarded = ['%s-image' % kname, d.getVar('KERNEL_MODULES_META_PACKAGE')] + \
        ['%s-image-%s' % (kname, t.lower()) for t in (d.getVar('KERNEL_IMAGETYPES') or '').split()]
    for pkg in (d.getVar('PACKAGES') or '').split():
        if pkg in guarded or pkg.startswith('%s-module-' % kname):
            d.prependVar('pkg_prerm:%s' % pkg, guard)
}
PACKAGESPLITFUNCS += "nilrt_add_running_kernel_guard"

pkg_prerm:${KERNEL_PACKAGE_NAME}-base:append:x64 () {
	cd "$D/${KERNEL_IMAGEDEST}"

	# Check that the current kernel image file (e.g. bzImage) is a
	# symlink and make sure is listed in the 'kernel-versions'
	# file. This will also create the 'kernel-versions' file if it
	# doesn't exist.
	if [ -L "${KERNEL_IMAGETYPE}" ]; then
		kpath=`readlink -f ${KERNEL_IMAGETYPE} 2>/dev/null`
		if [ -f "$kpath" ]; then
			kimage=`basename $kpath 2>/dev/null`
			if ! grep -xqs "$kimage" kernel-versions; then
				echo "$kimage" >> kernel-versions
			fi
		fi
	else
		echo "Error: $D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE} is not a symlink."
		echo "Refusing to uninstall default kernel"
		exit 1;
	fi

	# Also make sure the kernel being uninstalled is listed in
	# 'kernel-versions'. This simplifies error checking later.
	if ! grep -xqs "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" kernel-versions; then
		echo "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" >> kernel-versions
	fi

	# Sanity check the kernels listed in 'kernel-versions' are
	# present on disk.
	while read line; do
		if [ -f "$line" ]; then
			echo "$line"
		else
			echo "WARNING: kernel '$line' listed in '$D/${KERNEL_IMAGEDEST}/kernel-versions' not found on disk" 1>&2
		fi
	done <kernel-versions >kernel-versions.tmp
	mv -f kernel-versions.tmp kernel-versions

	# Make sure another kernel is available before proceeding. The kernel
	# being removed is not counted: 'opkg remove --autoremove' can remove its
	# image package first, so its entry may already be gone.
	if ! grep -vxFqs "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" kernel-versions; then
		echo "Error: Refusing to uninstall last available kernel."
		exit 1
	fi
}

pkg_postrm:${KERNEL_PACKAGE_NAME}-base:append:x64 () {
	cd "$D/${KERNEL_IMAGEDEST}"

	# Remove kernel name from 'kernel-versions' file. We're
	# relying on the prerm script for sanity checks (e.g. bzImage
	# is a symlink we have another kernel to fall back to etc.)
	while read line; do
		if [ ! "$line" = "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" ]; then
			echo "$line"
		fi
	done <kernel-versions >kernel-versions.tmp
	mv -f kernel-versions.tmp kernel-versions

	# If the symlink points to this kernel; update it.
	kpath=`readlink -f ${KERNEL_IMAGETYPE} 2>/dev/null`
	if [ -f "$kpath" ]; then
		kimage=`basename $kpath 2>/dev/null`
		if [ "$kimage" = "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" ]; then
			ln -f -s `tail -1 kernel-versions` "${KERNEL_IMAGETYPE}"
		fi
	fi
}

# The module packages rerun depmod as each one is removed, which leaves index
# files that no package owns. opkg removes the modules before the base, so on a
# live target, once the base is removed and the directory (not a symlink) is
# scanned without error and holds no module files (for example, built by
# DKMS), remove those files and the empty directories.
pkg_postrm:${KERNEL_PACKAGE_NAME}-base:append () {
	moddir="$D/lib/modules/${KERNEL_VERSION}"
	if [ "$1" = "remove" ] && [ -z "$D" ] && [ -d "$moddir" ] && [ ! -L "$moddir" ] && \
	   mods=`find "$moddir" -name '*.ko' -o -name '*.ko.*' 2>/dev/null` && [ -z "$mods" ]; then
		for f in alias alias.bin builtin.alias.bin builtin.bin dep dep.bin devname softdep symbols symbols.bin weakdep; do
			rm -f "$moddir/modules.$f"
		done
		find "$moddir" -depth -type d -exec rmdir {} \; 2>/dev/null || true
	fi
}

# The inherited image postrm (kernel.bbclass) removes the boot link whenever
# an image package is removed. When an old kernel is removed after an upgrade,
# the link points at the new kernel and must stay. Remove it only when it
# points at this package's image.
python __anonymous() {
    if d.getVar('KERNEL_IMAGETYPE_SYMLINK') != '1':
        return
    guard = """cd "$D/" || exit 1
case "`readlink ${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE} 2>/dev/null`" in
"${KERNEL_IMAGETYPE}-${KERNEL_VERSION}"|"./${KERNEL_IMAGETYPE}-${KERNEL_VERSION}"|"/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE}-${KERNEL_VERSION}") ;;
*) exit 0 ;;
esac
"""
    d.prependVar('pkg_postrm:%s-image-%s' % (d.getVar('KERNEL_PACKAGE_NAME'), d.getVar('KERNEL_IMAGETYPE').lower()), guard)
}
