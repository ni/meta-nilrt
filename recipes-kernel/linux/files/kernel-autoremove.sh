#!/bin/sh
# opkg post_invoke hook: after a successful transaction, remove superseded
# kernel images and their auto-installed modules. The running kernel and the
# newest installed kernel (the one the next boot uses) are always kept.
# Removal runs in a detached setsid worker, so opkg's post_invoke timeout
# cannot interrupt it. Each release is removed in its own transaction.

# opkg runs this hook with its own PATH. A fixed system PATH keeps a writable
# directory on it from supplying a command this root hook runs.
PATH=/usr/sbin:/usr/bin:/sbin:/bin
export PATH

# Nested 'opkg remove' runs this hook again; only the outer call prunes.
[ -n "$NILRT_KERNEL_AUTOREMOVE" ] && exit 0
[ -f /etc/natinst/safemode ] && exit 0
# Containers report the host's kernel release, so the running-kernel check
# cannot be trusted there.
[ -f /etc/natinst/nilrt-container ] && exit 0

cd /@KERNEL_IMAGEDEST@ || exit 0

IMAGE_PREFIX=kernel-image-@KERNEL_IMAGETYPE_LOWER@-

# Prune only when the next boot target (the bzImage symlink) is the newest entry
# in 'kernel-versions'. An interrupted upgrade can leave them different.
# Print the release the next boot uses, or nothing if the boot link and
# 'kernel-versions' disagree or the linked image is missing.
boot_release() {
	kpath=`readlink -f @KERNEL_IMAGETYPE@ 2>/dev/null`
	[ -f "$kpath" ] || return
	boot=`basename "$kpath"`
	boot=${boot#@KERNEL_IMAGETYPE@-}
	last=`tail -1 kernel-versions 2>/dev/null`
	last=${last#@KERNEL_IMAGETYPE@-}
	[ "$last" = "$boot" ] && echo "$last"
}

# Print a kernel release in the form OE uses for package names
# (legitimize_package_name), so it can be compared with names from opkg.
pkgname() {
	echo "$1" | tr '[:upper:]_@,/' '[:lower:]-++-'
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

# True if release $1 is older than release $2 (version sort). Builds of one
# version differ only by their Git hash, which does not give their order, so
# those are never treated as older.
older_than() {
	[ "$1" != "$2" ] || return 1
	[ "${1%-g*}" = "${2%-g*}" ] && [ "$1" != "${1%-g*}" ] && [ "$2" != "${2%-g*}" ] && return 1
	[ "`printf '%s\n%s\n' "$1" "$2" | sort -V | head -1`" = "$1" ]
}

# True if the installed image package $1 has the link-preserving postrm (see
# linux-nilrt.inc). Older image packages unlink the boot link during removal,
# and the hook cannot restore it until opkg returns, so their releases are kept.
link_guarded() {
	grep -qs nilrt-link-guard "/var/lib/opkg/info/$1.postrm"
}

# True if package $1 is a module package built for release $2. Modules are named
# kernel-module-<name>-<release>.
module_of() {
	case "$1" in kernel-module-*-"$2") return 0 ;; esac
	return 1
}

# Set when opkg could not take its lock, so the worker retries the pass.
locked=0

# Remove one superseded release: its image, kernel base and auto-installed
# modules, in one transaction. Skipped if an explicitly installed package
# still needs the kernel base.
remove_release() {
	kver=$1
	installed=`opkg list-installed 2>/dev/null | awk '{print $1}'`
	rel=
	# The image metapackages depend on the bzImage, so they go in the same
	# transaction or opkg refuses the removal.
	for dep in "$IMAGE_PREFIX$kver" "kernel-image-$kver" "kernel-$kver"; do
		echo "$installed" | grep -Fqx "$dep" && rel="$rel $dep"
	done
	[ -n "$rel" ] || return
	case " $rel " in *" $IMAGE_PREFIX$kver "*) link_guarded "$IMAGE_PREFIX$kver" || return ;; esac
	keep=0
	for dep in `dependents_of "kernel-$kver"`; do
		case " $rel " in *" $dep "*) continue ;; esac
		# Only this release's auto-installed modules go with it. Any other
		# dependent still needs the kernel base, so the release is kept.
		if module_of "$dep" "$kver" && auto_installed "$dep"; then rel="$rel $dep"; else keep=1; fi
	done
	[ "$keep" = 0 ] || return

	# Re-check the boot target right before removing, in case a transaction changed it.
	[ "`boot_release`" = "$bootrel" ] || return
	out=`NILRT_KERNEL_AUTOREMOVE=1 opkg remove --autoremove $rel </dev/null 2>&1`
	echo "$out" | logger -t kernel-autoremove
	case "$out" in *"Could not lock"*|*"privilege lock"*) locked=1 ;; esac

	# Safety net: relink the boot target if the image postrm left the link missing.
	if [ ! -L @KERNEL_IMAGETYPE@ ] && [ -f "@KERNEL_IMAGETYPE@-$bootrel" ]; then
		ln -s "@KERNEL_IMAGETYPE@-$bootrel" @KERNEL_IMAGETYPE@
	fi
}

prune() {
	bootrel=`boot_release`
	[ -n "$bootrel" ] || return
	newest=`pkgname "$bootrel"`

	# Only the standard image line is pruned: the newest bzImage package must be
	# installed, so an alternate kernel selected for boot is never touched.
	opkg list-installed "$IMAGE_PREFIX$newest" 2>/dev/null | grep -q . || return

	running=`pkgname "$(uname -r)"`
	installed=`opkg list-installed 2>/dev/null | awk '{print $1}'`
	for pkg in `echo "$installed" | grep "^$IMAGE_PREFIX"`; do
		kver=${pkg#"$IMAGE_PREFIX"}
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

# Detach the removal so opkg's post_invoke timeout cannot interrupt it.
[ -n "`boot_release`" ] || exit 0
# The inherited working directory can be deleted by opkg; move off it first.
cd / || exit 0
setsid sh "$0" --worker </dev/null >/dev/null 2>&1 &
exit 0
