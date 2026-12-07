# (C) Copyright 2015,
#  National Instruments Corporation.
#  All rights reserved.

SUMMARY = "CompactRIO support packages for NI Linux Real-Time distribution"
LICENSE = "MIT"

PACKAGE_ARCH = "${MACHINE_ARCH}"

inherit packagegroup

RDEPENDS:${PN} = "\
    niwatchdogpet \
"

RDEPENDS:${PN}:append:x64 = " crio-support-scripts"
