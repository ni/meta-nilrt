#!/bin/sh
# opkg post_invoke hook (ARM32): after a successful transaction, remove
# superseded kernel packages. The running kernel and the newest kernel (the
# one the next boot uses) are always kept.

# opkg runs this hook with its own PATH. A fixed system PATH keeps a writable
# directory on it from supplying a command this root hook runs.
PATH=/usr/sbin:/usr/bin:/sbin:/bin
export PATH

# Nested 'opkg remove' runs this hook again; only the outer call prunes.
[ -n "$NILRT_KERNEL_AUTOREMOVE" ] && exit 0
[ -f /etc/natinst/safemode ] && exit 0
[ -f /etc/natinst/nilrt-container ] && exit 0

# The ITB package version is "<kver>-r<rev>"; strip the revision.
newest_of() {
	itb=`opkg list-installed linux-nilrt-fitimage 2>/dev/null | awk '{print $3}'`
	echo "${itb%-r[0-9]*}"
}

# Print a kernel release in the form OE uses for package names
# (legitimize_package_name), so it can be compared with names from opkg.
pkgname() {
	echo "$1" | tr '[:upper:]_@,/' '[:lower:]-++-'
}

# Print the kernel release from the deployed FIT's root description, which is
# "<product>/<kver>/<machine>". Comparing the whole field avoids a substring
# hit, such as 6.18.1-rt1 inside 6.18.1-rt10.
fit_release() {
	d=`fdtget -t s /boot/linux_runmode.itb / description 2>/dev/null`
	d=${d#*/}
	echo "${d%%/*}"
}

# True if the deployed FIT (what U-Boot boots) is the newest installed kernel.
boot_ok() {
	[ "$(pkgname "$(fit_release)")" = "$newest" ] &&
		[ "$(pkgname "$(newest_of)")" = "$newest" ]
}

# Prune only releases older than the deployed FIT. A newer kernel installed
# before its FIT is deployed must not be treated as superseded.
older_than() {
	[ "$1" != "$2" ] || return 1
	[ "${1%-g*}" = "${2%-g*}" ] && [ "$1" != "${1%-g*}" ] && [ "$2" != "${2%-g*}" ] && return 1
	[ "`printf '%s\n%s\n' "$1" "$2" | sort -V | head -1`" = "$1" ]
}

# Print the packages that depend on $1, one per line.
dependents_of() {
	opkg whatdepends "$1" 2>/dev/null | awk -v p="$1" '
		/depends on / { t = $0; sub(/.*depends on /, "", t); split(t, b, " ")
			if (b[1] == p) { split($0, a, " "); print a[1] } }'
}

# True if package $1 is marked auto-installed in the opkg status database.
auto_installed() {
	awk -v p="$1" 'BEGIN { RS = ""; FS = "\n" }
		{ name = ""; auto = 0
		  for (i = 1; i <= NF; i++) {
			if ($i ~ /^Package: /) name = substr($i, 10)
			if ($i == "Auto-Installed: yes") auto = 1
		  }
		  if (auto && name == p) found = 1 }
		END { exit !found }' /var/lib/opkg/status
}

# True if package $1 is a module package built for release $2. Modules are named
# kernel-module-<name>-<release>.
module_of() {
	case "$1" in kernel-module-*-"$2") return 0 ;; esac
	return 1
}

# Set when opkg could not take its lock, so the worker retries the pass.
locked=0

# Remove one superseded release: its base and image packages, plus auto-installed
# modules, in one transaction. Skipped if an explicitly installed package still
# needs the kernel base.
remove_release() {
	kver=$1
	rel=
	# kernel-image-<kver> depends on kernel-<kver>, so both go together.
	for dep in "kernel-$kver" "kernel-image-$kver"; do
		echo "$installed" | grep -Fqx "$dep" && rel="$rel $dep"
	done
	[ -n "$rel" ] || return
	keep=0
	for dep in `dependents_of "kernel-$kver"`; do
		case " $rel " in *" $dep "*) continue ;; esac
		# Only this release's auto-installed modules go with it. Any other
		# dependent still needs the kernel base, so the release is kept.
		if module_of "$dep" "$kver" && auto_installed "$dep"; then rel="$rel $dep"; else keep=1; fi
	done
	[ "$keep" = 0 ] || return

	# Re-check the boot target right before removing, in case a transaction changed it.
	boot_ok || return
	out=`NILRT_KERNEL_AUTOREMOVE=1 opkg remove --autoremove $rel </dev/null 2>&1`
	echo "$out" | logger -t kernel-autoremove
	case "$out" in *"Could not lock"*|*"privilege lock"*) locked=1 ;; esac
}

prune() {
	newest=`newest_of`
	[ -n "$newest" ] || return
	newest=`pkgname "$newest"`
	# Nothing to prune unless the deployed FIT is the newest kernel.
	boot_ok || return

	running=`pkgname "$(uname -r)"`
	installed=`opkg list-installed 'kernel-*' 2>/dev/null | awk '{print $1}'`
	# Only act if the exact newest kernel base is installed; otherwise the parse
	# is wrong and nothing should be removed.
	echo "$installed" | grep -Fqx "kernel-$newest" || return

	# Kernel versions come from the kernel-<kver> base and kernel-image-<kver> packages.
	kvers=`echo "$installed" | sed -n -e 's/^kernel-\([0-9][^ ]*\)$/\1/p' -e 's/^kernel-image-\([0-9][^ ]*\)$/\1/p' | sort -u`
	for kver in $kvers; do
		[ "$kver" = "$running" ] && continue
		[ "$kver" = "$newest" ] && continue
		older_than "$kver" "$newest" || continue
		remove_release "$kver"
	done
}

if [ "$1" = "--worker" ]; then
	# Another opkg command can hold the lock, and opkg does not wait for it.
	# Retry the pass until the lock is free (up to 10 minutes).
	tries=0
	while :; do
		locked=0
		prune
		[ "$locked" = 1 ] || break
		tries=$((tries + 1))
		[ "$tries" -lt 60 ] || break
		sleep 10
	done
	exit 0
fi

# Nothing to prune unless U-Boot has a deployed FIT to boot from.
[ -f /boot/linux_runmode.itb ] || exit 0

# Detach the removal so opkg's post_invoke timeout cannot interrupt it.
# The inherited working directory can be deleted by opkg; move off it first.
cd / || exit 0
setsid sh "$0" --worker </dev/null >/dev/null 2>&1 &
exit 0
