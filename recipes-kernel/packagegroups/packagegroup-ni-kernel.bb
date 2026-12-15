SUMMARY = "Default kernel packages for the NI Linux Real-Time distribution"
LICENSE = "MIT"

# The kernel packages are machine specific.
PACKAGE_ARCH = "${MACHINE_ARCH}"

inherit packagegroup

# Above the r0.<kernel PKGR>.<n> revisions built before, so devices with them
# upgrade to this packagegroup.
PR = "r1"

# Lets 'opkg install nilrt-kernel' install this packagegroup.
RPROVIDES:${PN} = "nilrt-kernel"

RDEPENDS:${PN}:append:x64 = "\
	kernel-image-bzimage \
	packagegroup-kernel-modules-essential \
"

RDEPENDS:${PN}:append:xilinx-zynq = "\
	linux-nilrt-fitimage \
	kernel-modules \
"

NI_KERNEL_PKGDATA_DEPENDS = "virtual/kernel:do_packagedata"
NI_KERNEL_PKGDATA_DEPENDS:append:x64 = " packagegroup-kernel-modules-essential:do_packagedata"
NI_KERNEL_PKGDATA_DEPENDS:append:xilinx-zynq = " linux-nilrt-fitimage:do_packagedata"
do_package[depends] += "${NI_KERNEL_PKGDATA_DEPENDS}"

# The kernel packages are not versioned by name, so an older package already
# on the device would satisfy an unversioned dependency. Pin each dependency to
# the exact version built with this packagegroup. PKGV is the base kernel
# version. PKGR is this recipe's own PR service counter, not the kernel PKGR,
# because the kernel PKGR resets whenever its SRCREV changes. The counter
# changes whenever a pinned dependency changes, so the packagegroup upgrades
# even when the base kernel version is unchanged.
#
# Pinning the metapackages alone does not move their modules, so the members of
# kernel-modules and the essential modules packagegroup are pinned as well, and
# so is the kernel base package they all depend on.
python do_package:prepend() {
    pn = d.getVar('PN')
    rdepends = bb.utils.explode_dep_versions2(d.getVar('RDEPENDS:' + pn) or '')
    kernel_info = None
    for kpkg in ('kernel-image-bzimage', 'kernel-modules', 'packagegroup-kernel-modules-essential', 'linux-nilrt-fitimage'):
        if kpkg not in rdepends:
            continue
        info = oe.packagedata.read_subpkgdata(kpkg, d)
        rdepends[kpkg] = ['= %s-%s' % (info['PKGV'], info['PKGR'])]
        if kernel_info is None and kpkg in ('kernel-image-bzimage', 'kernel-modules'):
            kernel_info = info
    if kernel_info is None:
        bb.fatal('packagegroup-ni-kernel: no kernel-image-bzimage or kernel-modules dependency for MACHINE %s' % d.getVar('MACHINE'))
    kernel_version = '%s-%s' % (kernel_info['PKGV'], kernel_info['PKGR'])
    for mpkg in ('kernel-modules', 'packagegroup-kernel-modules-essential'):
        if mpkg not in rdepends:
            continue
        members = bb.utils.explode_deps(oe.packagedata.read_subpkgdata(mpkg, d).get('RDEPENDS:' + mpkg, ''))
        for member in members:
            info = oe.packagedata.read_subpkgdata(member, d)
            rdepends[member] = ['= %s-%s' % (info['PKGV'], info['PKGR'])]
            # Only kernel packages carry the kernel version. Other recipes' packages
            # have their own versions, so pinning them here would never be met.
            for dep in bb.utils.explode_deps(info.get('RDEPENDS:' + member, '')):
                if dep not in members and dep.startswith('kernel-'):
                    rdepends[dep] = ['= ' + kernel_version]
    # The local version suffix (the git count) varies between builds, so use the
    # base version only, as packagegroup-kernel-modules-essential does.
    kernel_abiversion = oe.utils.read_file(d.expand('${PKGDATA_DIR}/kernel-depmod/kernel-abiversion'))
    if not kernel_abiversion:
        bb.fatal('Unable to read the kernel version from the kernel pkgdata')
    d.setVar('PKGV', kernel_abiversion.split('-')[0])
    d.setVar('RDEPENDS:' + pn, bb.utils.join_deps(rdepends, commasep=False))
}
