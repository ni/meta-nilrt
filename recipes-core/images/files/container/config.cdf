<?xml version="1.0"?>
<?CDF VERSION="7.0"?>
<INSTALLATION>
        <STACK NAME="{3CDECBF0-04E7-462E-BDD2-2AD4D9B02235}" TYPE="GOLD" OPKGSYSTEM="YES" VERSION="%version%">
                <TITLE>Linux RT System Image 2027 Q1</TITLE>
                <ABSTRACT>For use with: LabVIEW 2027 Q1, LabVIEW 2026 Q1, LabVIEW 2025 Q1 and SystemLink. Provides the software necessary to manage an NI Linux Real-Time target. This software enables SSH, so it is highly recommended that you change your admin password after installation.</ABSTRACT>
                <STACKITEM TYPE="REQUIRED" NAME="{4C0005F7-54D1-492B-A7E7-C1E58BD9B972}" VERSION="%version%" OLDESTCOMPATIBLEVERSION="%version%" TITLE="SystemLink Base Image"/>
                <STACKITEM TYPE="REQUIRED" NAME="{E1F8B131-C385-4351-A9A4-F41E7544DB9C}" VERSION="%version%" OLDESTCOMPATIBLEVERSION="%version%" TITLE="Linux RT System Image Feed Configuration (Override)"/>
</STACK>
<SOFTPKG NAME="{E1F8B131-C385-4351-A9A4-F41E7544DB9C}" VERSION="%version%" TYPE="HIDDEN" OLDESTCOMPATIBLEVERSION="%version%">
        <TITLE>Linux RT System Image Feed Configuration (Override)</TITLE>
        <IMPLEMENTATION>
                <OS VALUE="NI-Linux x64"><OSVERSION VALUE="7.0"/></OS>
                <CODEBASE FILENAME="/etc/opkg/ni-software.conf"/>
                <CODEBASE FILENAME="/etc/opkg/ni-third-party.conf"/>
                <DEPENDENCY>
                        <SOFTPKG NAME="{4C0005F7-54D1-492B-A7E7-C1E58BD9B972}" VERSION="%version%">
                                <TITLE>SystemLink Base Image (dkms)</TITLE>
                        </SOFTPKG>
                </DEPENDENCY>
        </IMPLEMENTATION>
</SOFTPKG>
<SOFTPKG NAME="{4C0005F7-54D1-492B-A7E7-C1E58BD9B972}" VERSION="%version%" TYPE="HIDDEN" OLDESTCOMPATIBLEVERSION="%version%" PROVIDESOS="YES">
        <TITLE>SystemLink Base Image</TITLE>
        <IMPLEMENTATION>
                <OS VALUE="NI-Linux x64"><OSVERSION VALUE="7.0"/></OS>
                <CODEBASE FILENAME="nilrt-base-system-image-x64.tar" TYPE="TAR"/>
        </IMPLEMENTATION>
</SOFTPKG>
</INSTALLATION>
