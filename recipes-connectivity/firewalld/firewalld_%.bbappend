# Order firewalld symmetrically around the network-facing services at boot.
#
# By default firewalld registers at priority 20 (S20/K20). On start that puts it
# after sshd (S09) and around avahi (S21) and the NI service hooks (S25), so a
# listener can accept traffic before the ruleset is loaded. On stop K20 tears
# firewalld down before systemWebServer (K35), avahi (K36) and nisvcloc (K39),
# while networking stays up until K80; with CleanupOnExit=yes that flushes the
# rules and leaves those ports exposed for the rest of the shutdown.
#
# D-Bus (S02) is firewalld's only hard runtime dependency, so start at S03 to
# come up before every listener, and stop at K81 (just after networking, K80)
# so the firewall is torn down only once the network path is already down.
INITSCRIPT_PARAMS = "start 03 2 3 4 5 . stop 81 0 1 6 ."

# Start firewalld only when SystemSettings firewall.enabled in ni-rt.ini is
# true; it is off by default, leaving the network unfiltered.
#
# Each time firewalld is about to start (at boot or by hand), first reconcile
# the NI drop-ins offline with ni-firewall-apply, so the daemon comes up with
# them applied and nothing runs while the firewall is disabled. restart waits
# for the old daemon to exit, so the apply sees it stopped and works offline.
do_install:append () {
	initscript=${D}${sysconfdir}/init.d/firewalld
	sed -i \
		-e '/^\. \/etc\/init\.d\/functions$/a\
\
firewalld_enabled() {\
	nirtcfg=/usr/local/natinst/bin/nirtcfg\
	if [ ! -x "$nirtcfg" ]; then\
		echo "firewalld: $nirtcfg not found, cannot read SystemSettings firewall.enabled" >&2\
		return 1\
	fi\
	enabled=$("$nirtcfg" --get section=SystemSettings,token=firewall.enabled,value=false) || return 1\
	[ "$(echo "$enabled" | tr "[:upper:]" "[:lower:]")" = "true" ]\
}' \
		-e '/^pidfile=/a\
\
firewalld_apply_dropins() {\
	[ -x /usr/bin/ni-firewall-apply ] || return 0\
	# Already running: start does nothing, so there is nothing to apply first.\
	[ -f "$pidfile" ] && kill -0 "$(cat "$pidfile")" 2>/dev/null && return 0\
	# A failed apply must not keep the firewall down.\
	/usr/bin/ni-firewall-apply --wait || echo "firewalld: ni-firewall-apply failed, starting anyway" >&2\
}' \
		-e '/^[[:space:]]*start)$/a\
        firewalld_enabled || { echo "firewalld is disabled (SystemSettings firewall.enabled)"; exit 0; }' \
		-e '/^[[:space:]]*restart)$/a\
        firewalld_enabled || { echo "firewalld is disabled (SystemSettings firewall.enabled)"; "$0" stop; exit 0; }' \
		-e '/^[[:space:]]*restart)$/,/;;/s/^\([[:space:]]*start-stop-daemon --stop --quiet --pidfile \$pidfile\)$/\1 --retry 5/' \
		-e '/^[[:space:]]*echo -n "Starting firewalld: "$/i\
        firewalld_apply_dropins' \
		$initscript
	if ! grep -q '^firewalld_enabled() {$' $initscript || \
	   ! grep -A1 -E '^[[:space:]]*start\)$' $initscript | grep -q 'firewalld_enabled ||' || \
	   ! grep -A1 -E '^[[:space:]]*restart\)$' $initscript | grep -q 'firewalld_enabled ||'; then
		bbfatal "could not add the firewall.enabled check to the firewalld init script"
	fi
	if ! grep -q '^firewalld_apply_dropins() {$' $initscript || \
	   [ "$(grep -c '^[[:space:]]*firewalld_apply_dropins$' $initscript)" != 2 ] || \
	   ! grep -q -- '--pidfile \$pidfile --retry 5$' $initscript; then
		bbfatal "could not add the ni-firewall-apply step to the firewalld init script"
	fi
}

# meta-oe deletes ${datadir}/polkit-1 when polkit is not a distro feature. Once udisks2
# (via fwupd) pulls polkit in at runtime, polkit rejects every firewall-cmd call without
# the FirewallD actions. Restore them as a postfunc so they land after that deletion.
# With polkit enabled, upstream's install-data-hook already installs the policy, so skip.
install_firewalld_polkit_policy () {
	if ${@bb.utils.contains('DISTRO_FEATURES', 'polkit', 'false', 'true', d)}; then
		install -d ${D}${datadir}/polkit-1/actions
		install -m 0644 ${S}/config/org.fedoraproject.FirewallD1.server.policy.in \
			${D}${datadir}/polkit-1/actions/org.fedoraproject.FirewallD1.policy
	fi
}
do_install[postfuncs] += "install_firewalld_polkit_policy"
