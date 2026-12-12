SUMMARY = "Default kernel packages for the NI Linux Real-Time distribution"
LICENSE = "MIT"

# The kernel packages are machine specific.
PACKAGE_ARCH = "${MACHINE_ARCH}"

inherit packagegroup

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
# the exact version built with this packagegroup. PKGV follows the kernel so a
# kernel upgrade also upgrades this packagegroup. PKGR is left to this recipe,
# so the PR service bumps it whenever a pinned dependency changes.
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
    d.setVar('PKGV', kernel_info['PKGV'])
    d.setVar('RDEPENDS:' + pn, bb.utils.join_deps(rdepends, commasep=False))
}
