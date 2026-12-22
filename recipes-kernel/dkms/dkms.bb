SUMMARY = "Dynamic Kernel Module System (DKMS)"
DESCRIPTION = "DKMS is a framework designed to allow individual kernel modules to be upgraded without changing the whole kernel. It is also very easy to rebuild modules as you upgrade kernels."
HOMEPAGE = "https://github.com/dkms-project/dkms/"
BUGTRACKER = "https://github.com/dkms-project/dkms/issues"
SECTION = "kernel"
LICENSE = "GPL-2.0-only"
LIC_FILES_CHKSUM = "file://COPYING;md5=570a9b3749dd0463a1778803b12a6dce"


PV = "3.5.1"


SRC_URI = "\
	git://github.com/dkms-project/dkms.git;protocol=https;branch=main \
	file://0001-autoinstall-all-kernels.patch \
"

SRCREV = "cb46b0edab2302f5f992c2b68d0e654290456652"


# dkms does not ship a configure script and is not autotools-based.
# Running standard oe_runconf/autotools tasks results in errors:
#   ./configure: No such file
# Therefore skip both tasks and call `make install` manually.
do_configure[noexec] = "1"
do_compile[noexec] = "1"


do_install() {
	oe_runmake install DESTDIR=${D} SBIN=${sbindir} LIBDIR=${libdir}/dkms MODDIR=${nonarch_base_libdir}/modules KCONF=${sysconfdir}/kernel
	install -Dm 0755 dkms_common.postinst ${D}${libdir}/dkms/common.postinst
	install -Dm 0755 dkms_autoinstaller ${D}${libdir}/dkms/dkms_autoinstaller
	install -Dm 0755 debian_kernel_install.d ${D}${sysconfdir}/kernel/install.d/40-dkms.install
	install -Dm 0755 debian_kernel_postinst.d ${D}${sysconfdir}/kernel/postinst.d/dkms
	install -Dm 0755 debian_kernel_prerm.d ${D}${sysconfdir}/kernel/prerm.d/dkms
}

INSANE_SKIP:${PN} += "dev-deps"


FILES:${PN} += " \
	${datadir}/bash-completion/* \
	${datadir}/zsh/* \
	${libdir}/dkms/common.postinst \
	${libdir}/dkms/dkms_autoinstaller \
"

RDEPENDS:${PN} += " \
	bash \
	gcc \
	kernel-dev \
	kernel-devsrc \
	kmod \
	make \
	patch \
"

