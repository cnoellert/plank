# Linux virtual-display transition recovery

A live RandR switch can fail after the driver disables the previous output.
The Linux Host candidate based on 1.8.2 restores a verified working layout
in that case. The driver may still reject the requested mode. This carries
forward the Linux Host change from `509a3f65` into the consolidated tree.

## Recovery contract

Before changing a virtual layout, the supervisor reads a bounded
`xrandr --current --prop` snapshot through its existing unprivileged transient
command runner. A restorable snapshot has the qualified DP-0/DP-2 geometry,
mode, refresh rate, primary output, framebuffer, EDIDs and `non-desktop`
properties. Unknown active outputs, rotation, unsupported modes, incomplete
identity data and unrecognized geometry refuse the change before mutation.
An existing virtual framebuffer larger than its active modes is preserved
exactly, within the configured 8192 by 2160 ceiling. A single active output
may be at the origin or exactly centered in the boot framebuffer. The unused
secondary may be hidden or connected and inactive. Recovery preserves its
original visibility and the primary position. A new single-output request
still requires the exact framebuffer, origin and hidden secondary.

On Rocky 9, `xrandr` can place a single monitor at the origin despite a
nonzero `--pos`. If the restore command succeeds and only that offset
differs, the supervisor checks ownership again and runs
`plank-display-recenter` as the session user. The helper checks the current
framebuffer, primary output, mode dimensions and single active controller.
It sets the controller position through RandR without changing the mode or
enabling another output. A fresh snapshot must match the saved layout.
No other mismatch qualifies for a position adjustment.

The requested command runs once. Its exit status and a fresh topology read
must both agree with the request. On failure, including a command that leaves
no active outputs, the supervisor attempts the captured layout once and
independently verifies the resulting geometry and properties. It never invents
a replacement resolution or repeats the failed request.

Restoration is tied to the same active user login, display environment, X socket
and authority-file identity. Replaced EDIDs, connector changes, unrelated output
changes, lost session ownership or unreadable observations refuse a stale
restore. These checks bound recovery; they cannot make multiple external RandR
operations atomic or recover an unavailable X server. A failed restoration is
reported explicitly. The request still fails when the previous desktop is
recovered, so a failed requested layout is never reported as successful.

The change does not restart the display manager, modify persistent Xorg/Host
configuration, expand the mode allowlist, change physical-display leases, or
alter the Client/wire protocol. Display snapshots and authentication cookies
are not logged. Cookies are not read by the new ownership checks.

## Verification

`bash tests/display/test-virtual-display-transition.sh` exercises the production
parser and transaction code with synthetic RandR observations. Set
`PLANK_DISPLAY_SANITIZERS=1` to run with AddressSanitizer and UndefinedBehaviorSanitizer.
Coverage includes single/dual layouts, either primary side, exact saved refresh,
partial command failure, false success, malformed output, failed restoration,
identity changes and loss of ownership during each observation.

The full Rocky Host build runs the same fixture before packaging and reports
`host_virtual_display_rollback_gate=pass`. The installed hardware check still
requires an idle test workstation with independent console access. Record
the original layout, exercise supported single and dual transitions in the
same login, return to the original layout, and check it independently after
disconnecting. Keep forced blank-screen and ownership failures in fixtures.
