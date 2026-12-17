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

# Alternate kernels include this file too. Their module packages would claim
# the same hook path, so only the primary kernel ships the hook.
NILRT_AUTOREMOVE_HOOK = "${@'1' if d.getVar('LINUX_KERNEL_TYPE') == 'standard' else '0'}"

# Removes superseded kernels after each opkg transaction (see the scripts). It
# has its own unversioned package so images that don't need it, such as the
# safemode initramfs, don't pull in kernel-modules.
PACKAGES =+ "${KERNEL_PACKAGE_NAME}-autoremove"
ALLOW_EMPTY:${KERNEL_PACKAGE_NAME}-autoremove = "1"
DESCRIPTION:${KERNEL_PACKAGE_NAME}-autoremove = "Superseded kernel cleanup opkg hook"
FILES:${KERNEL_PACKAGE_NAME}-autoremove = "${@bb.utils.contains('NILRT_AUTOREMOVE_HOOK', '1', '${sysconfdir}/opkg/post_invoke.d/kernel-autoremove', '', d)}"
# The ARM hook reads the FIT description with fdtget, which ships in dtc.
RDEPENDS:${KERNEL_PACKAGE_NAME}-autoremove:append:xilinx-zynq = " dtc"
# The hook runs its removal in a setsid worker so opkg's post_invoke timeout
# cannot interrupt it.
RDEPENDS:${KERNEL_PACKAGE_NAME}-autoremove:append = " util-linux-setsid"

# Lowercase image type, as used in the kernel-image-<type> package names.
KERNEL_IMAGETYPE_LOWER = "${@d.getVar('KERNEL_IMAGETYPE').lower()}"

SRC_URI:append:x64 = " file://kernel-autoremove.sh"

kernel_do_install:append:x64() {
	if [ "${NILRT_AUTOREMOVE_HOOK}" != "1" ]; then
		return 0
	fi
	install -d ${D}${sysconfdir}/opkg/post_invoke.d
	sed -e 's|@KERNEL_IMAGEDEST@|${KERNEL_IMAGEDEST}|g' \
	    -e 's|@KERNEL_IMAGETYPE@|${KERNEL_IMAGETYPE}|g' \
	    -e 's|@KERNEL_IMAGETYPE_LOWER@|${KERNEL_IMAGETYPE_LOWER}|g' \
	    ${UNPACKDIR}/kernel-autoremove.sh > ${D}${sysconfdir}/opkg/post_invoke.d/kernel-autoremove
	chmod 0755 ${D}${sysconfdir}/opkg/post_invoke.d/kernel-autoremove
}

# ARM32 has no kernel-image-bzimage; the hook keys off the ITB version and the
# kernel-<kver> packages instead (see the script).
SRC_URI:append:xilinx-zynq = " file://kernel-autoremove-arm.sh"

kernel_do_install:append:xilinx-zynq() {
	if [ "${NILRT_AUTOREMOVE_HOOK}" != "1" ]; then
		return 0
	fi
	install -d ${D}${sysconfdir}/opkg/post_invoke.d
	install -m 0755 ${UNPACKDIR}/kernel-autoremove-arm.sh ${D}${sysconfdir}/opkg/post_invoke.d/kernel-autoremove
}

# Containers built before the marker existed have /init and no nilrt-container
# marker. The first start removes /postinst, so the persistent container opkg
# wrapper is the other signal. Runmode devices have neither. The base and hook
# postinsts both create the marker, so the guards see it whichever package is
# upgraded first.
NILRT_CONTAINER_MARKER = "if [ -f /init ] && { [ -f /postinst ] || [ -f /usr/local/bin/opkg ]; }; then install -d /etc/natinst && touch /etc/natinst/nilrt-container; fi"

pkg_postinst_ontarget:${KERNEL_PACKAGE_NAME}-autoremove () {
	${NILRT_CONTAINER_MARKER}
}

pkg_postinst_ontarget:${KERNEL_PACKAGE_NAME}-base:append:xilinx-zynq () {
	${NILRT_CONTAINER_MARKER}
}

# The base prerm reads the deployed FIT with fdtget, which ships in dtc.
RDEPENDS:${KERNEL_PACKAGE_NAME}-base:append:xilinx-zynq = " dtc"

pkg_prerm:${KERNEL_PACKAGE_NAME}-base:append:xilinx-zynq () {
	if [ "$1" = "remove" ] && [ -z "$D" ] && [ ! -f /etc/natinst/nilrt-container ]; then
		if [ "`uname -r`" = "${KERNEL_VERSION}" ]; then
			echo "Error: Refusing to uninstall the running kernel ${KERNEL_VERSION}."
			exit 1
		fi
		# U-Boot boots the deployed FIT. Its release needs these modules, so
		# removing the base would leave the next boot without them.
		sel=`fdtget -t s /boot/linux_runmode.itb / description 2>/dev/null`
		sel=${sel#*/}
		sel=${sel%%/*}
		if [ "$sel" = "${KERNEL_VERSION}" ]; then
			echo "Error: Refusing to uninstall ${KERNEL_VERSION}, which the deployed runmode image boots."
			exit 1
		fi
	fi
}

do_shared_workdir:append() {
	cp -rf ./* ${STAGING_KERNEL_BUILDDIR}
}

pkg_postinst_ontarget:${KERNEL_PACKAGE_NAME}-base:append:x64 () {
	# Container marker, created before the safemode exit below.
	${NILRT_CONTAINER_MARKER}

	# The postinst is intended to be run when new kernels are installed
	# in runmode so that uninstalling them works correctly.
	# It does not make sense to run this on safemode. So skip.
	[ -f /etc/natinst/safemode ] && exit 0

	cd "$D/${KERNEL_IMAGEDEST}"

	# A bzImage that is a symlink is the boot target; a plain file is the kernel
	# booted before this package was installed. The list and the new boot link
	# are both staged before anything live changes. A failed publish rolls back
	# the steps before it.
	recovered=
	legacy=
	renamed=
	if [ -L "${KERNEL_IMAGETYPE}" ]; then
		kpath=`readlink -f ${KERNEL_IMAGETYPE} 2>/dev/null`
		if [ -f "$kpath" ]; then
			recovered=`basename $kpath 2>/dev/null`
			case "$recovered" in "${KERNEL_IMAGETYPE}"-*) ;; *) recovered= ;; esac
		fi
	elif [ -f "${KERNEL_IMAGETYPE}" ]; then
		legacy=1
		recovered="${KERNEL_IMAGETYPE}-`uname -r`"
	elif [ -e "${KERNEL_IMAGETYPE}" ]; then
		echo "ERROR: $D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE} is neither a file nor a symbolic link"
		exit 1
	fi

	publish_fail() {
		rm -f kernel-versions.tmp "${KERNEL_IMAGETYPE}.new"
		if [ -n "$renamed" ]; then
			mv -f "${KERNEL_IMAGETYPE}-`uname -r`" "${KERNEL_IMAGETYPE}"
		fi
		echo "ERROR: $1"
		exit 1
	}

	# Move the entry to the end so a same-release upgrade does not leave a
	# duplicate; the last entry is the boot target.
	# A missing list is normal, and grep exits 1 when no other entries remain.
	# Any other failure must not replace the existing list.
	rc=0
	if [ -e kernel-versions ]; then
		grep -vxF "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" kernel-versions >kernel-versions.tmp || rc=$?
	else
		true >kernel-versions.tmp || rc=2
	fi
	if [ "$rc" -le 1 ] && [ -n "$recovered" ] && [ "$recovered" != "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" ]; then
		present=0
		grep -Fxqs "$recovered" kernel-versions.tmp || present=$?
		case "$present" in
		0) ;;
		1) echo "$recovered" >>kernel-versions.tmp || rc=2 ;;
		*) rc=2 ;;
		esac
	fi
	if [ "$rc" -le 1 ]; then
		echo "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" >>kernel-versions.tmp || rc=2
	fi
	if [ "$rc" -gt 1 ]; then
		publish_fail "could not stage $D/${KERNEL_IMAGEDEST}/kernel-versions"
	fi

	rm -f "${KERNEL_IMAGETYPE}.new"
	ln -s "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" "${KERNEL_IMAGETYPE}.new" || \
		publish_fail "could not stage $D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE}"

	if [ -n "$legacy" ]; then
		mv "${KERNEL_IMAGETYPE}" "${KERNEL_IMAGETYPE}-`uname -r`" 2>/dev/null || \
			publish_fail "could not move existing $D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE} file"
		renamed=1
	fi

	had_list=0
	if [ -e kernel-versions ]; then
		mv -f kernel-versions kernel-versions.old || \
			publish_fail "could not back up $D/${KERNEL_IMAGEDEST}/kernel-versions"
		had_list=1
	fi
	if ! mv -f kernel-versions.tmp kernel-versions; then
		[ "$had_list" -eq 1 ] && mv -f kernel-versions.old kernel-versions
		publish_fail "could not update $D/${KERNEL_IMAGEDEST}/kernel-versions"
	fi

	if ! mv -f "${KERNEL_IMAGETYPE}.new" "${KERNEL_IMAGETYPE}"; then
		if [ "$had_list" -eq 1 ]; then
			mv -f kernel-versions.old kernel-versions
		else
			rm -f kernel-versions
		fi
		publish_fail "could not switch $D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE} to the new kernel image"
	fi
	rm -f kernel-versions.old
}

pkg_prerm:${KERNEL_PACKAGE_NAME}-base:append:x64 () {
	cd "$D/${KERNEL_IMAGEDEST}"

	# Never remove the running kernel (e.g. via 'opkg autoremove' after an
	# upgrade); its modules are needed until the next boot. Containers report
	# the host's kernel release, so the check does not apply there.
	if [ "$1" = "remove" ] && [ -z "$D" ] && [ "`uname -r`" = "${KERNEL_VERSION}" ] && [ ! -f /etc/natinst/nilrt-container ]; then
		echo "Error: Refusing to uninstall the running kernel ${KERNEL_VERSION}."
		exit 1
	fi

	# The checks below only apply to removal. An upgrade keeps the boot state
	# that the postinst wrote, and a single-entry 'kernel-versions' must not
	# block it.
	[ "$1" = "remove" ] || exit 0

	# Check that the current kernel image file (e.g. bzImage) is a symlink.
	# Its target is the boot entry to keep, so it is staged below rather than
	# written to the live 'kernel-versions' file.
	recovered=
	if [ -L "${KERNEL_IMAGETYPE}" ]; then
		kpath=`readlink -f ${KERNEL_IMAGETYPE} 2>/dev/null`
		if [ -f "$kpath" ]; then
			recovered=`basename $kpath 2>/dev/null`
		fi
	else
		echo "Error: $D/${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE} is not a symlink."
		echo "Refusing to uninstall default kernel"
		exit 1;
	fi

	# Only regular, non-symlink versioned images are kept. A symlink or other
	# file would leave postrm pointing the boot link at something that is not a
	# kernel.
	valid_image() {
		case "$1" in "${KERNEL_IMAGETYPE}"-*) ;; *) return 1 ;; esac
		[ -f "$1" ] && [ ! -L "$1" ]
	}

	# Stage the new list in a temporary file. A copy made by cat reports read
	# errors, which the loop status does not. The live list is replaced only if
	# every read and write succeeds.
	ok=1
	if [ -e kernel-versions ]; then
		cat kernel-versions >kernel-versions.in 2>/dev/null || ok=0
	else
		true >kernel-versions.in || ok=0
	fi
	true >kernel-versions.tmp || ok=0
	if [ "$ok" -eq 1 ]; then
		have_recovered=0
		while read line; do
			if valid_image "$line"; then
				echo "$line" >>kernel-versions.tmp || ok=0
			else
				echo "WARNING: kernel '$line' listed in '$D/${KERNEL_IMAGEDEST}/kernel-versions' is not a kernel image on disk" 1>&2
			fi
			[ "$line" = "$recovered" ] && have_recovered=1
		done <kernel-versions.in
		if [ -n "$recovered" ] && [ "$have_recovered" -eq 0 ] && valid_image "$recovered"; then
			echo "$recovered" >>kernel-versions.tmp || ok=0
		fi
	fi
	rm -f kernel-versions.in
	if [ "$ok" -ne 1 ] || ! mv -f kernel-versions.tmp kernel-versions; then
		rm -f kernel-versions.tmp
		echo "Error: could not update $D/${KERNEL_IMAGEDEST}/kernel-versions"
		exit 1
	fi

	# Make sure a valid kernel image from another release remains. Count only
	# versioned images that exist on disk; the release being removed does not
	# count because its image may already be gone.
	remaining=0
	while read line; do
		[ "$line" = "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" ] && continue
		valid_image "$line" && remaining=$((remaining + 1))
	done <kernel-versions
	if [ "$remaining" -lt 1 ]; then
		echo "Error: Refusing to uninstall last available kernel."
		exit 1
	fi
}

pkg_postrm:${KERNEL_PACKAGE_NAME}-base:append:x64 () {
	cd "$D/${KERNEL_IMAGEDEST}"

	# Only removal changes the boot state. An upgrade keeps the entry the
	# postinst wrote, which may be the boot target for the same release.
	[ "$1" = "remove" ] || exit 0

	# Remove kernel name from 'kernel-versions' file. We're
	# relying on the prerm script for sanity checks (e.g. bzImage
	# is a symlink we have another kernel to fall back to etc.)
	# The live list is replaced only if the filter and the rename both succeed.
	rc=0
	if [ -e kernel-versions ]; then
		grep -vxF "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" kernel-versions >kernel-versions.tmp || rc=$?
	else
		true >kernel-versions.tmp || rc=2
	fi
	if [ "$rc" -gt 1 ] || ! mv -f kernel-versions.tmp kernel-versions; then
		rm -f kernel-versions.tmp
		echo "ERROR: could not update $D/${KERNEL_IMAGEDEST}/kernel-versions"
		exit 1
	fi

	# If the symlink points to this kernel; update it.
	kpath=`readlink -f ${KERNEL_IMAGETYPE} 2>/dev/null`
	if [ -f "$kpath" ]; then
		kimage=`basename $kpath 2>/dev/null`
		if [ "$kimage" = "${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" ]; then
			ln -f -s `tail -1 kernel-versions` "${KERNEL_IMAGETYPE}"
		fi
	fi
}

# The OE image postrm (kernel.bbclass) removes the boot link unconditionally,
# which leaves no boot image until the hook relinks it after opkg returns. Keep
# the link when it points at another release. The hook only prunes releases
# whose postrm carries this marker, so older packages are left alone.
python __anonymous() {
    if d.getVar('KERNEL_IMAGETYPE_SYMLINK') != '1':
        return
    guard = """# nilrt-link-guard
# The check below and the inherited unlink use paths relative to the current
# directory. The cleanup worker runs opkg from the boot directory, so resolve
# them from the target root.
cd "$D/" || exit 1
link=`readlink ${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE} 2>/dev/null`
case "$link" in
"${KERNEL_IMAGETYPE}-${KERNEL_VERSION}"|"./${KERNEL_IMAGETYPE}-${KERNEL_VERSION}"|"${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE}-${KERNEL_VERSION}") ;;
*) exit 0 ;;
esac
"""
    d.prependVar('pkg_postrm:%s-image-%s' % (d.getVar('KERNEL_PACKAGE_NAME'), d.getVar('KERNEL_IMAGETYPE_LOWER')), guard)

    # On x64 the base prerm does not run when only the image package (or its
    # metapackage) is removed, so refuse removal of the selected boot image.
    # Zynq boots the FIT, which the FIT package protects.
    prerm = """# nilrt-image-guard
cd "$D/" || exit 1
if [ "$1" = "remove" ] && [ -L "${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE}" ]; then
    selected=`readlink -f "${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE}" 2>/dev/null`
    this=`readlink -f "${KERNEL_IMAGEDEST}/${KERNEL_IMAGETYPE}-${KERNEL_VERSION}" 2>/dev/null`
    if [ -n "$selected" ] && [ "$selected" = "$this" ]; then
        echo "Error: ${KERNEL_IMAGETYPE}-${KERNEL_VERSION} is the selected boot image. Remove the base package first."
        exit 1
    fi
fi
"""
    if d.getVar('MACHINE') == 'x64':
        d.prependVar('pkg_prerm:%s-image-%s' % (d.getVar('KERNEL_PACKAGE_NAME'), d.getVar('KERNEL_IMAGETYPE_LOWER')), prerm)
}
