SUMMARY = "Schema validation just got Pythonic"
DESCRIPTION = "\
schema is a library for validating Python data structures, such as those \
obtained from config-files, forms, external services or command-line parsing, \
converted from JSON/YAML (or something else) to Python data-types.\
"
HOMEPAGE = "https://github.com/keleshev/schema"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://LICENSE-MIT;md5=7e70914c99a6ec706baa9fad5e0502df"


SRC_URI[sha256sum] = "e86cc08edd6fe6e2522648f4e47e3a31920a76e82cce8937535422e310862ab5"


inherit pypi setuptools3

BBCLASSEXTEND = "native nativesdk"
