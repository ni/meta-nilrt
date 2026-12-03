# Embedded UI Login: User Story 3981439

Work item: [3981439](https://dev.azure.com/ni/DevCentral/_workitems/edit/3981439)

## Status

The current changes are an **LXDM prototype**, not a verified or approved final
solution. The x64 packages build, but a target image has not been built with
these changes and the console login has not been tested. The work item could
not be read from this environment because it requires authentication; confirm
its architectural and acceptance requirements before completion.

## Approach

Currently, the startup script runs `startxfce4` as `lvuser`, so the desktop
opens without asking for a username or password. With the prototype, the script
starts LXDM instead. LXDM starts the display, shows a login screen, and opens
the XFCE desktop after the user logs in.

- Keep the existing `ui.enabled` and `x11=false` checks to decide whether to
  start the graphical UI.
- Start LXDM as a background service and stop its `lxdm-binary` process when
  the service stops.
- Use XFCE as the default desktop. Turn off LXDM autologin and password skipping,
  and ask the user to enter a username. This also lets us test `lvuser`, whose
  UID is 500.
- Use NILRT's common PAM settings to check the login, account, password and
  session, and include the PAM packages LXDM needs.
- Add LXDM to `xserver-xfce-init`, which is already included in the graphical
  image through the XFCE package group.

Whether a user can log in with an empty password still depends on the common
PAM policy. Turning off password skipping does not change that policy. On an
upgraded device, existing configuration files may also override the new
defaults, so we need to check them separately.

Related story [3981443](https://dev.azure.com/ni/DevCentral/_workitems/edit/3981443/)
requires LabVIEW programs configured for startup to continue running at device
startup. The prototype does not intentionally change LabVIEW startup, but this
has not been verified. In particular, do not assume that a program can access
the display before an XFCE user session exists.

## Prerequisites And Considerations

- An x64 NILRT build environment with the checked-out upstream layers, Docker,
  Pyrex, BitBake and the normal NILRT package feeds configured. The tested
  distro configuration uses SysV init, X11 and PAM.
- A disposable x64 target with a connected display and keyboard, a recoverable
  image, and an independent management or console path. Changing login behavior
  can lock users out of the graphical session.
- At least one local account with a known, non-empty password and a valid login
  shell. Do not record credentials in test logs or the PR.
- A target with LabVIEW Real-Time and a representative configured startup
  application, with a way to observe its activity without logging into XFCE.
  Include an application with a local front panel if that workflow is supported.
- The `ui.enabled` setting under `[systemsettings]` in
  `/etc/natinst/share/ni-rt.ini`; its default is disabled. The boot command line
  must not contain `x11=false` for the positive login test.
- Verify PAM policy, account lockout, password expiry, SELinux enforcement,
  session permissions and target-specific display drivers on the actual image.
  Do not disable security controls merely to make the test pass.
- This prototype changes the SysV path. The existing systemd service has not
  been adapted or verified, and systemd support is not established by this
  work.

## Display Manager Selection

| Candidate | Findings | Decision |
| --- | --- | --- |
| LXDM | The checked-out OpenEmbedded layer provides LXDM 0.5.3 with a GTK greeter, X11 and PAM support; NILRT already lists it in an extra package feed. It is described as lightweight, but the packaged release is from 2015. | Provisional candidate because it is already available and fits the existing X11/SysV stack. Maintenance suitability and security behavior remain open. |
| GDM | A recipe is present, but it requires systemd and additional GNOME components; NILRT currently selects SysV init. | Not a direct fit for the current distro configuration. |
| greetd / greetdm | No greetd recipe was found in the checked-out layers. A usable configuration would also need a greeter, X11 session startup and NILRT integration. | Requires additional packaging and integration before comparison on the target. |
| Existing custom launcher | Directly starts XFCE as `lvuser`; it is not an authentication manager. | Does not satisfy the login requirement by itself. |

No target measurements of image size, runtime memory, startup time or
maintenance effort have been made. [LightDM](https://github.com/ubuntu/lightdm)
is another actively developed lightweight alternative, but no recipe was found
in the checked-out layers and it requires a separate greeter. Revisit the final
selection if current upstream maintenance is mandatory.

## Changes And Deliverables

| File | Change |
| --- | --- |
| [xserver-xfce-init.bb](../recipes-xfce/xserver-xfce-init/xserver-xfce-init.bb) | Adds the LXDM runtime dependency and removes dependencies specific to the old direct launcher. |
| [xserver-xfce](../recipes-xfce/xserver-xfce-init/xserver-xfce-init/xserver-xfce) | Replaces direct XFCE autologin with LXDM start and stop commands. |
| [xserver-xfce.conf](../recipes-xfce/xserver-xfce-init/xserver-xfce-init/xserver-xfce.conf) | Retains the UI enablement check and removes the `lvuser` home and user settings. |
| [lxdm_%.bbappend](../recipes-graphics/lxdm/lxdm_%.bbappend) | Sets the XFCE session and greeter options, installs NILRT PAM configuration, and adds PAM runtime dependencies. |
| [lxdm-pam-nilrt](../recipes-graphics/lxdm/lxdm/lxdm-pam-nilrt) | Connects LXDM to the common PAM stacks and required modules. |
| [This document](embedded-ui-login-3981439.md) | Records the approach, verification and outstanding work. |

The build produces `lxdm` and `xserver-xfce-init` IPKs under
`build/tmp-glibc/deploy/ipk/` in this workspace. The package version and
architecture directories can differ between builds. A final image, target
test results and PR are still deliverables, not completed outputs.

## Verification Performed

- `bitbake -n xserver-xfce-init lxdm` resolved the x64 dependency graph.
- `bitbake -c package_write_ipk lxdm xserver-xfce-init` completed successfully;
  LXDM was rebuilt again after the greeter configuration change.
- The generated LXDM IPK was inspected: autologin remained commented out,
  `session=/usr/bin/startxfce4`, `skip_password=0`, and the user list was
  disabled. Its control metadata included the declared PAM dependencies.
- Shell syntax checks passed for the SysV launcher and its sourced configuration.

These checks do not prove that an image includes the updated packages or that
the display, authentication, session, logout or SELinux behavior works on a
target.

## How To Test

1. From the parent NILRT checkout, enter the configured build environment:

   ```sh
   . ./ni-oe-init-build-env
   bitbake -c package_write_ipk lxdm xserver-xfce-init
   ```

2. Build the appropriate x64 image using the repository's normal feed and image
   procedure. For the base system image, the parent NILRT README specifies
   building `packagefeed-ni-core` and `package-index` before
   `nilrt-base-system-image`. Confirm that the final image or package manifest
   contains the updated LXDM and XFCE init packages; the older image artifacts
   in the workspace predate this prototype.
3. Install the newly built image on a disposable target using the normal target
   provisioning process. Confirm `/etc/lxdm/lxdm.conf` contains the intended
   session and prompt settings, no enabled `autologin` entry, and that
   `/etc/pam.d/lxdm` includes the common PAM stacks. Check for retained or
   locally modified configuration on upgrade tests.
4. Set `ui.enabled="True"` in the `[systemsettings]` section of
   `/etc/natinst/share/ni-rt.ini`, ensure `x11=false` is absent from the boot
   command line, and reboot. Expect an interactive username and password
   prompt, with no automatic `lvuser` session.
5. Enter a valid username and password. Expect an XFCE session running as that
   user; check identity and home directory in a terminal. Log out and expect
   the greeter to return. Repeat with `lvuser` if it is an intended account.
6. Try an incorrect password and an invalid username. Expect no session. Test
   disabled or locked accounts, password expiry and any configured failed-login
   policy, and confirm the results match NILRT's PAM policy. Test empty-password
   behavior separately against the intended image policy.
7. Set `ui.enabled="False"` and reboot; expect no graphical greeter or XFCE
   session. Separately test `x11=false` using the target's supported boot
   configuration, then restore the normal boot configuration.
8. Check display and keyboard operation, session ownership, logout/relogin,
   service stop/restart, boot logs, and SELinux denials with the intended
   enforcement mode. Record target model, image version, configuration, results
   and any failures without including passwords.

### LabVIEW Startup Regression

1. On the existing image, configure a representative LabVIEW startup
  application using the supported deployment procedure. Establish a baseline
  after reboot using an observable application output, such as a log, external
  signal, or remote status. Record its expected startup and behavior.
2. Deploy the prototype image with the same startup application and enable the
  embedded UI. Reboot and leave the greeter untouched. Verify through the same
  independent observation that the application starts and performs its
  expected work before anyone logs in.
3. Log in and then log out. Verify that the application continues to run and
  that its behavior is not disrupted by either action. Reboot with the UI
  disabled and verify startup again.
4. If the application has a local front panel, separately verify its expected
  display and interaction after login, and record whether it can operate before
  a graphical session exists. Repeat with customer-enabled autologin once a
  supported option is implemented. Compare against the baseline and record
  any changes in startup timing or behavior.

These are planned acceptance tests for story 3981443; they have not been run.

## Pending Work And Challenges

- Perform the target tests above, including the disabled-UI and failed-login
  cases, and build and verify the actual image and package manifest.
- Implement and test a supported customer opt-in to graphical autologin,
  including its security implications and interaction with LabVIEW startup.
- Verify story 3981443 with a deployed LabVIEW startup application, including
  startup before graphical login and any supported local front-panel workflow.
- Compare the candidates' XFCE compatibility, Yocto support, image footprint
  and real-time latency under equivalent target workloads. Investigate the
  `meta-wayland` greetdm recipe, which is not present in this checkout.
- Resolve LXDM's PAM session failure handling: the upstream source logs a
  failed `pam_open_session` but continues. Assess the security impact and fix
  or reject this candidate before production use.
- Confirm whether the 2015 LXDM release meets the project's maintenance and
  security requirements. Compare a maintained alternative if needed, including
  packaging cost, target resource usage and SysV compatibility.
- Verify upgrade behavior for existing LXDM configuration and assess whether
  changing the package dependency and login user affects existing workflows.
- Review systemd behavior if that init system is in scope; it has not been
  implemented for this change.
- Obtain access to the work item, confirm all acceptance criteria, complete
  review and target verification, and only then publish the PR. No PR has been
  published for this prototype.

Note*
1. SysV init is a Linux startup system that runs scripts, typically in init.d, to start and stop services.

2. startxfce4 is a command that starts the XFCE graphical desktop session.

3. LXDM is a lightweight graphical login manager. When embedded UI is enabled, it:

   i) Starts the X display server and shows a login prompt.
   ii) Checks the username and password using PAM.
   iii) Starts an XFCE desktop session for the authenticated user.
   iv) Shows the login prompt again when the user logs out.