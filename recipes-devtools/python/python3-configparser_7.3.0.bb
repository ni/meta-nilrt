SUMMARY = "This module provides the ConfigParser class which implements a basic configuration language which provides a structure similar to what's found in Microsoft Windows INI files."
SECTION = "devel/python"
HOMEPAGE = "https://docs.python.org/3/library/configparser.html"
LICENSE = "MIT"

LIC_FILES_CHKSUM = "file://LICENSE;md5=2e21c3f75eb8d9427c8a611a8e83e9d6"

SRC_URI[sha256sum] = "2e148379c75806e4ab879bea6245774c65b6206236f4b3d74d8231cb1c46c741"

DEPENDS += "python3-setuptools-scm-native python3-coherent-licensed-native"
inherit pypi python_setuptools_build_meta

BBCLASSEXTEND = "native nativesdk"
