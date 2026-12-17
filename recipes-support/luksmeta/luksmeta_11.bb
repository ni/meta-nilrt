SUMMARY = "LUKSMeta"
DESCRIPTION = "Welcome to LUKSMeta! LUKSMeta is a simple library for storing \
metadata in the LUKSv1 header. This library is licensed under the GNU LGPLv2+."
HOMEPAGE = "https://github.com/latchset/luksmeta"
SECTION = "security"
LICENSE = "LGPL-2.1-or-later"
LIC_FILES_CHKSUM = "\
	file://COPYING;md5=4e9dfcb21c14eb0c40ae8ba436d3bb7a \
"

DEPENDS = "\
    cryptsetup \
"


SRC_URI = "\
    https://github.com/latchset/luksmeta/releases/download/v${PV}/${BP}.tar.bz2 \
"
SRC_URI[sha256sum] = "0a9649fec5643cdd33329bda01e1826754e653818b9532464c7dff49af47a3cb"


inherit autotools pkgconfig

# ==============================================================================
# PACKAGING
# ==============================================================================


BBCLASSEXTEND = "native"
