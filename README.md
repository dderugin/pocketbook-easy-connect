# Easy Connect — browser, FTP and SSH access for PocketBook

Manage files on your PocketBook e-reader from a web browser. Use
FTP for wireless transfers or SSH for remote shell access. Easy Connect uses
Dropbear and vsftpd, runs without root, and works independently of CoolReader.

- **Browser file access:** browse, upload, download, rename and remove files and folders on a phone or laptop.
- **Wireless book transfers:** upload, download, rename and organize files with FTP.
- **SSH and secure file transfer:** use a password or public key for shell access,
  SFTP, and SCP.
- **Background services:** run WEB, SSH and FTP independently. They continue after closing
  the interface. Reopen the app to stop a service.
- **Library refresh and Wi-Fi updates:** rescan books after transfers and check
  for verified application updates from the reader.

[Downloads](https://readertools.eu/easy-connect/downloads/) · [Installation](https://readertools.eu/easy-connect/installation/) · [Manual](https://readertools.eu/easy-connect/manual/) · [Latest release](https://github.com/dderugin/pocketbook-easy-connect/releases/latest) · [Report an issue](https://github.com/dderugin/pocketbook-easy-connect/issues)

## Quick start

1. Download the shared install ZIP from the guide. For an upgrade, stop all running
   services and close Easy Connect before replacing files over USB.
2. Merge `applications` and `system` into the reader's USB storage root, safely
   eject, and open **Applications → EasyConnect**. Tap the **Wi-Fi** toolbar icon to connect.
3. Open **WEB** and tap **Start WEB**. On a phone or laptop connected to the same Wi-Fi,
   open the address shown on the reader and enter its access code. Use the upload
   buttons or the **⋯** menu beside an item to manage files and folders.
4. For FTP or SSH, open its tab, set a password, and use the connection details
   shown there. After transferring books, refresh the Library in Easy Connect.
   Use **Stop** when you finish with a service.

FTP is unencrypted. Start **SSH** and use SFTP or SCP for encrypted transfers. See the guide's
[SSH instructions](https://readertools.eu/easy-connect/manual/#ssh),
[FTP instructions](https://readertools.eu/easy-connect/manual/#ftp) and
[security notes](https://readertools.eu/easy-connect/manual/#security).

## Supported readers

One shared **ARMv7 Linux softfp** package recognizes the 20 model IDs listed
below. Experimental entries still need firmware and physical-device qualification.

Recognition enables startup and update compatibility checks; it does **not**
prove runtime compatibility. Added models still require pinned firmware library
checks and physical acceptance. Release packaging requires a passing firmware report for each of the five
non-experimental models. The other 15 model IDs are explicitly marked experimental
in the package metadata and still require qualification. No firmware versions or qualification results are
invented for the added models.

InkPad One (1030) needs a separate hard-float build. Android models, including
InkPad Eo, Color Note and InkPad X Pro, need a separate Android implementation.
InkPad 3 Pro (740-2/740-3) requires USB installation for this release. Its model
IDs are omitted from the package update rules so version 0.3.2 updaters can read
the package; model recognition and normal operation are unaffected.

Model IDs and platform distinctions were checked against the
[KOReader PocketBook device registry](https://github.com/koreader/koreader/blob/master/frontend/device/pocketbook/device.lua);
current products are listed in the [PocketBook catalog](https://products.pocketbook.ch/).

The shared package version is **0.3.3**. Known models use API-based firmware
admission, matching the shared CoolReader policy: firmware patch/build numbers
are not an exact-version whitelist. The latest known API level at or below the
installed firmware is selected (6.10/6.11); unknown models and API levels below
6.10 are rejected. Compatible softfp system libraries remain necessary.

| Model | Status | Firmware snapshot for qualification | Portrait size |
| --- | --- | --- | --- |
| Basic Lux 4 / PB618 | Experimental | Not yet qualified (API 6.10+ required) | 758 × 1024 |
| Verse Lite / PB619 | Experimental | Not yet qualified (API 6.10+ required) | 758 × 1024 |
| Touch Lux 5 / PB628 | Experimental | Not yet qualified (API 6.10+ required) | 758 × 1024 |
| Verse / PB629 | Experimental | Not yet qualified (API 6.10+ required) | 758 × 1024 |
| Touch HD 3 / PB632 | Firmware checks passed | U632.6.11.2001 | 1072 × 1448 |
| Color / PB633 | Experimental | Not yet qualified (API 6.10+ required) | 1072 × 1448 |
| Verse Pro / PB634 | Firmware checks passed | U634.6.10.3425 | 1072 × 1448 |
| Verse Pro Color / PB634K3 | Experimental | Not yet qualified (API 6.10+ required) | 1072 × 1448 |
| Era / PB700 | Firmware checks passed | U700.6.10.3209 | 1264 × 1680 |
| Era Color / PB700K3 | Experimental | Not yet qualified (API 6.10+ required) | 1264 × 1680 |
| Era Lite / PB710 | Experimental | Not yet qualified (API 6.10+ required) | 1264 × 1680 |
| InkPad 3 / PB740 | Experimental | Not yet qualified (API 6.10+ required) | 1404 × 1872 |
| InkPad 3 Pro / PB740-2 | Experimental | Not yet qualified (API 6.10+ required) | 1404 × 1872 |
| InkPad 3 Pro / PB740-3 | Experimental | Not yet qualified (API 6.10+ required) | 1404 × 1872 |
| InkPad Color / PB741 | Experimental | Not yet qualified (API 6.10+ required) | 1404 × 1872 |
| InkPad Color 3 / PB743K3 | Firmware checks passed | U743k3.6.10.2854 | 1404 × 1872 |
| InkPad Lite / PB970 | Experimental | Not yet qualified (API 6.10+ required) | 825 × 1200 |
| InkPad X / PB1040 | Experimental | Not yet qualified (API 6.10+ required) | 1404 × 1872 |
| InkPad Color 2 / PB743C | Experimental | Not yet qualified (API 6.10+ required) | 1404 × 1872 |
| InkPad 4 / PB743G | Firmware checks passed | U743g.6.11.1683 | 1404 × 1872 |

Firmware snapshots record the software checks performed for the five qualified
profiles; compatible patch/build updates are also admitted. Experimental entries
have startup and update-admission coverage, but no qualified firmware snapshot.
Physical acceptance of this release, including scanner behavior, Wi-Fi, suspend,
USB and PTY availability, remains pending on every reader. Earlier PB632 builds
have limited physical SSH/FTP evidence, which does not validate this binary.

## Wi-Fi updates

The top bar in version 0.3.2 has native **Check for updates** (two circular arrows)
and **Version** (information) icons in every tab. Connect to Wi-Fi, choose Check for updates, and confirm Download
when a newer compatible version is available. The download uses HTTPS with
certificate verification; a SHA-256 check and package/model/API checks run before
anything is installed. The stable channel compares numeric MAJOR.MINOR.PATCH
versions and never offers a downgrade.

Checking and downloading leave WEB, SSH, FTP and active connections running. After
verification, choose **Restart now** to explicitly stop all services and install,
or **Later** to keep them running. A staged update installs on a later launch
when all services have stopped. Reopening the interface while services are
running keeps the current runtime in place. Home, Back and ordinary app exit
continue to leave services running. Closing/backgrounding during a transfer
cancels it without replacing the installed app.

The launcher switches a prepared copy into place, preserving configuration,
password verifiers, SSH host keys, custom files and logs. It recovers an
interrupted directory switch and uses the previous controller to roll back if
the updated interface fails its first run. It does not restart services after an
update. Save diagnostics and check `ui.log` if installation fails.

**Install 0.3.0 or later over USB once** to obtain the updater and stable launcher; 0.2.x
cannot update itself. Later releases use the shared Wi-Fi channel. The stable
launcher remains in place during Wi-Fi updates; a release that needs a different
bootstrap must explicitly require USB installation. The seven-file install ZIP
stores its version/family/API registry in the ZIP comment, keeping metadata out
of the reader's Library. Wi-Fi updates use the same release ZIP as USB installs.

## Screenshots and controls

UI previews rendered from the 0.3.2 application code with the native PocketBook
toolbar and font. These show a Touch HD 3-sized layout; they are not
physical-device captures. Layout and firmware styling can vary by reader.
The address `192.0.2.1` and account `ec-build` are examples; use the values
shown on your device.

| SSH tab | FTP tab |
| --- | --- |
| [![SSH tab with service controls, authentication choices and connection details](docs/screenshots/0.3.2/ssh.png)](docs/screenshots/0.3.2/ssh.png) | [![FTP tab with service controls, password access, ports and starting folder](docs/screenshots/0.3.2/ftp.png)](docs/screenshots/0.3.2/ftp.png) |

The toolbar has **Home** and **Connect Wi-Fi** on the left, then **Refresh Library**, **Save diagnostics**,
**Check for updates** and **Version** on the right. Home closes the interface and starts a Library
refresh. Running services continue. Reopen Easy Connect and press
**Stop** in the corresponding tab to end a service. The previews show both
services stopped; SSH “Key or password” is an example selection.

Select either image to view it at full size. See the
[web manual](https://readertools.eu/easy-connect/manual/)
for installation and connection steps.

## Implemented

- Portable C controller and diagnostics command.
- Dropbear SSH: public key, app-specific password, or either method.
- Persistent per-device Ed25519 host keys and host-key fingerprint output.
- Configuration validation, private runtime staging, exclusive session lock,
  server supervision, startup checks, and a background controller independent of the UI.
- Three InkView tabs, WEB, SSH and FTP, each with service status, independent Start/Stop
  buttons, connection details and saved configuration.
- Native firmware Home, refresh and diagnostics icons with the system application-caption font.
- On-device password setup with masked entry and confirmation, plus SSH public
  key count/location and server fingerprint.
- vsftpd FTP as the **launching user**, with either a separate application
  password or explicit anonymous access. Optional privileged launches can use chroot.
- Separate device build/package scripts, checksummed source dependencies, and
  automated controller/real SSH integration tests.

Normal operation uses the launching account, with no fixed UID or username and
no root requirement. Host integration tests exercise actual SSH/FTP sessions;
firmware probes run the ARM service tools and core operations under each pinned
runtime. They cannot establish the physical reader's kernel or account policy.

## Build and test on a computer

Requirements: CMake 3.18+, C compiler, Make, Python 3, OpenSSL development files,
libcurl and zlib development files, and OpenSSH client/keygen for integration tests. No Python is needed on the reader.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure

# Explicit network step; subsequent builds use the verified offline cache.
python3 tools/dependencies.py fetch
python3 tools/dependencies.py build --service dropbear
python3 tests/test_ssh.py build/easy-connect
python3 tools/dependencies.py build --service vsftpd
python3 tests/test_ftp.py build/easy-connect
python3 tests/test_background.py build/easy-connect
python3 tests/test_sessions.py build/ec-ui-test

# Render all service tabs from the actual C drawing code. Native assets remain local.
python3 tools/native_theme.py work/firmware/pb632-native-theme.pbt --output work/native-ui-reference/pb632
python3 tools/preview-ui.py --build build --theme-reference work/native-ui-reference/pb632 --out work/ui-preview
```

For Homebrew OpenSSL on macOS, append
`--openssl-prefix /opt/homebrew/opt/openssl@3` to the dependency build command
(use the actual installed prefix). Linux builds need OpenSSL development headers.
If CMake cannot find OpenSSL, configure with `-DOPENSSL_ROOT_DIR=/path/to/openssl`.
Linux and macOS support controller, SSH and FTP development tests. The macOS
vsftpd build disables unavailable wtmp logging and Linux-style address-space caps;
these compatibility changes do not apply to the Linux/ARM build.
Tests listen only on loopback and use disposable keys and credentials.
CTest includes controller, core filesystem/credential, UI, and offline packaging
and dependency tests. The integration commands above exercise real daemons and
independent service lifecycles. See [the test coverage matrix](tests/README.md)
for covered behavior and the remaining SDK/device validation gaps.

## Build the shared reader package

The platform, version, CPU flags and model registry live in
`config/pocketbook.json`; pinned firmware archives are in `config/firmware.json`.
CMake and the daemon builds use the same ARMv7-A/NEON/VFPv3 softfp flags. The
SDK's static crypto retains its own recorded ARM attributes; the supported
models are checked with Cortex-A7 emulation. CPU/library ABI compatibility for
additional models needs qualification before enabling them.

On macOS or Linux with Docker and its Buildx component:

```sh
bash tools/build-shared-docker.sh
```

The wrapper mounts source read-only and stores build caches in the
`easy-connect-pocketbook-armv7-softfp-work` volume. It runs tests as a non-root
account on the Docker engine’s native architecture, so rootless SSH/FTP cases
are executed without translating the host daemons. On ARM64 Docker engines,
x86_64 binary translation must be enabled for the SDK compiler tools. The image
provides their x86 libraries while keeping host tests and QEMU native.
First setup downloads and
verifies the pinned SDK, daemon sources and five firmware archives. No runtime
firmware files or SDK archive are included in either release ZIP.

To reuse existing local CoolReader input caches without making Easy Connect
depend on that application:

```sh
EC_SDK_VOLUME=coolreader-pocketbook-armv7-softfp-work \
EC_ARCHIVE_CACHE=/path/to/pocketbook-coolreader/work/downloads \
EC_RUNTIME_CACHE=/path/to/pocketbook-coolreader/work/qualification \
bash tools/build-shared-docker.sh
```

`POCKETBOOK_SDK` can select the pinned SDK on a native Linux x86_64 build host.
The same pipeline can run with `bash tools/build-docker.sh` after installing
build-essential, cmake, Python, OpenSSL development headers, OpenSSH client,
libarchive-tools, curl, git, QEMU ARM 9.2+, e2fsprogs and squashfs-tools. The Docker wrapper
includes a pinned modern emulator. Native Linux builders can use
`bash tools/fetch-qemu.sh /tmp/ec-qemu-arm` and set `EC_QEMU=/tmp/ec-qemu-arm`;
this copies a build tool without registering or changing system emulation. The historical
`toolchain-touch-hd3.cmake` filename forwards to the shared toolchain.

Before packaging, the pipeline runs native controller/UI/SSH/FTP/session tests,
then checks the five packaged ARM executables and bundled SFTP helper against
all five firmware dependency closures and verifies the native theme has the caption style and all six toolbar icons. QEMU probes exercise password/filesystem operations, real SSH key and
password login, file transfers with SFTP and both SCP modes, authentication
rejection, passive FTP transfers and anonymous FTP. The UI loader is checked separately; physical rendering and device events
remain unverified. Static crypto symbols are hidden from firmware libraries, and
the launcher applies the firmware executable-stack compatibility setting.

Outputs:

- `dist/easy-connect-pocketbook-armv7-softfp-0.3.3.zip`
- `dist/easy-connect-pocketbook-armv7-softfp-0.3.3-sources.zip`
- Their `.sha256` files.

The install ZIP still contains only seven runtime files: the launcher, five
executables and factory configuration. Source, notices, build metadata and the
firmware verification report remain in the separate companion archive for the
computer. Missing or stale firmware/binary/source evidence blocks packaging.

## Install and configure

For an upgrade, press **Stop** in each running service tab, then tap the
**Home** icon before connecting USB and replacing files. Closing the UI alone
leaves its background controller and any running services active. If files were
replaced while services were running, safely eject USB and fully power the
reader off and on before testing the installed build.

1. Extract/merge the ZIP into the reader's USB storage root.
2. Factory configuration is included as `system/share/easy-connect/easy-connect.conf.default`.
   The app reads it when no saved `easy-connect.conf` exists. Saved settings always
   take precedence; changing a setting in the UI writes `easy-connect.conf`.
3. SSH and FTP initially use separate application passwords. Press **Start** in
   each tab to set its password, then press **Start** again to run the service.
   For SSH key access, select **Public key** and import your `.pub` key over USB.
4. Safely eject USB, open **Applications → EasyConnect**, and tap the **Wi-Fi** toolbar icon.
5. Start the desired service. Closing or backgrounding the app leaves services running; reopen it and press **Stop** to end them.

The ZIP includes factory configuration only, with no shared password or anonymous
access enabled. It never includes saved `easy-connect.conf`, credentials or host
keys, so upgrades preserve them. The app creates state and daemon configuration
files as needed; missing credentials prompt for setup instead of being shipped as
empty placeholder files. It does not modify CoolReader files or firmware system accounts.
Services do not automatically start at boot. They can run with the interface closed;
Wi-Fi keepalive and suspend/USB behavior still need physical-device validation.

### Device interface

The **SSH**, **FTP** and **WEB** tabs share the same layout. The connection card
shows the command or address, service status and sign-in details. The main button
connects Wi-Fi when needed and starts or stops the selected service.
Open **Settings** to make changes, then tap **Done** to return. You can edit
settings while offline or view them while the service is running.

- **SSH** shows the host fingerprint on its main screen. Settings include the
  port, sign-in method, public-key file path and password controls. The main
  screen also shows SFTP and SCP commands.
- **FTP** shows its starting folder on the main screen. Settings include the
  control and passive ports, starting folder and password or anonymous access.
- **WEB** defaults to port **8080**, internal storage (`/mnt/ext1`), and a fresh
  access code each time WEB starts.

- **Access code** asks for the code shown on the reader.
- **Basic Auth** uses the browser’s native sign-in prompt. Set a username and a
  password of at least 12 characters in WEB **Settings**. Stop WEB before changing
  either credential.
- **No authentication** gives anyone who can reach the WEB port access to change
  shared files.

WEB uses plain HTTP, which leaves Basic Auth credentials and file transfers
unencrypted. Use it on trusted Wi-Fi and press **Stop** when you finish.

In the browser, search within the current folder or tap a file to download it.
Use the **⋯** menu to rename or
remove an item, or download a folder as a ZIP (under 4 GiB and 65,535 entries).
Removing a folder permanently removes its contents. Uploads and renames preserve
existing items with the same name. **Upload folder** preserves the structure of files selected by the
browser. Use **New folder** for empty folders.

The default share excludes the internal `system` folder. Hidden entries, symbolic
links, and Easy Connect’s installation and state folders are excluded from browsing.

The interface checks the device IP address every second. When it detects a connection,
**Connect Wi-Fi** becomes **Start** for the selected service. A running service can
still be stopped after Wi-Fi disconnects.
The **Home** icon on the left closes Easy Connect. Beside it, the **Wi-Fi** icon
disables airplane mode if needed, enables Wi-Fi, and connects to a saved network.
If no saved network is available, the firmware opens its network picker. The
connection runs asynchronously, reports success or failure, and updates the
address automatically. The Wi-Fi icon is dimmed and disabled while connected,
and becomes available again after the connection is lost. Running services continue through the overlay.
The circular-arrow icon
refreshes the Library, and the native diagnostics icon saves a diagnostics report.

Changes save immediately and survive app restarts. Stop a service before editing
its settings. Home, Back, closing and backgrounding leave services and active
transfers running. Reopen Easy Connect and press **Stop** in the corresponding tab
to end a service. The controller exits and removes its staged credentials when
all services have stopped. After a reboot, start each service when you need it.

Each password is entered twice with masked input and saved as a salted verifier.
Existing passwords are never displayed. Public key import is currently via USB;
the UI reports the file location and entry count.

### Refresh the PocketBook Library

After copying, renaming or removing books over FTP/SSH, tap the **circular-arrow icon** in the top bar of
either tab. SSH/FTP can remain running, including active transfers. The action
also works without Wi-Fi. It asks the firmware's `/ebrmain/bin/scanner.app` to rescan;
the firmware may display a scanning screen. Open Library after it finishes.

While a refresh runs, its icon is dimmed and the status message shows progress. Services can still be
started or stopped. Existing connections remain active while the firmware scanner
temporarily takes the screen, including until Easy Connect returns to the foreground.
Files still being uploaded may need another refresh after the upload completes.
A background supervisor watches for the scanner's completion message,
then dismisses only the scanner instance it started. It never kills the system's
persistent scanner. A two-minute timeout prevents a stuck temporary scanner from remaining open. The app reports failures and keeps
`system/share/easy-connect/library-scan.log` for diagnostics. Missing firmware
scanner support is reported on screen. Refreshing does not reset the Library
database or erase reading history.

Every normal app exit, including the Home icon, Back and a firmware close event,
also refreshes the Library automatically. Easy Connect hands off a fresh scan
and closes without waiting for it or interrupting either service. An in-progress
manual scan is replaced by this final scan. Files uploaded after this scan need
a later refresh; reopen the app and tap Refresh, or close it again. The final scanner has the same two-minute
limit and only manages its own scanner instance; its result is recorded in
`system/share/easy-connect/library-exit-scan.log`. An unavailable scanner or a
startup failure is recorded in `ui.log` without preventing exit. Force-killing
the process cannot run an exit action.

This firmware integration still needs
physical acceptance testing on each model.

### Background services

The UI reconnects to its controller through a private socket under
`/tmp/easy-connect-UID/`. The controller runs as the launching account and owns
its WEB, SSH and FTP processes. They continue even if the UI is force-closed.
Only the same account can control it, and Stop targets its owned processes
rather than trusting saved PID files. Existing settings are shown and locked
for running services after reopening the UI. No additional executable is
installed: the existing `easy-connect` tool also runs the headless controller.

For command-line control of UI-started services:

```sh
system/share/easy-connect/bin/easy-connect background-status
system/share/easy-connect/bin/easy-connect background-stop ssh
system/share/easy-connect/bin/easy-connect background-stop ftp
system/share/easy-connect/bin/easy-connect background-stop web
```

`background-start ssh|ftp|web` also starts the shared controller on demand.
The developer command `serve ssh|ftp|web|both` continues to run in the foreground
and stops its own services on Ctrl-C/SIGTERM.

### SSH public keys

Generate a client key on the computer:

```sh
ssh-keygen -t ed25519 -f ~/.ssh/pocketbook
```

Copy the **public** `pocketbook.pub` contents to
`system/share/easy-connect/state/authorized_keys` over USB. Multiple keys may be
listed one per line. Keep the private client key on the computer. Use `auth=key`.
The screen reports the actual device account name and address:

```sh
ssh -T -p 2222 -i ~/.ssh/pocketbook DEVICE_USER@DEVICE_IP '/bin/sh -i'
```

Compare the server fingerprint with the device screen before accepting it.
SSH sessions have the launching account's permissions; ordinary launches do not
provide root access. Firmware may deny PTY allocation to the normal reader account.
The connection hint uses `ssh -T` to skip PTY allocation and `/bin/sh -i` to show
a shell prompt over ordinary pipes. The shell may print "can't access tty; job
control turned off"; basic commands still work. Terminal applications and job
control require PTY access. Physical-reader verification remains pending.

### SFTP and SCP file transfers

Start **SSH** on the PocketBook. SFTP and SCP share the shell service’s address,
port, username, SSH key or password, and server fingerprint.

```sh
# Browse files interactively.
sftp -P 2222 DEVICE_USER@DEVICE_IP

# Upload a book, then download it.
scp -P 2222 book.epub DEVICE_USER@DEVICE_IP:/mnt/ext1/
scp -P 2222 DEVICE_USER@DEVICE_IP:/mnt/ext1/book.epub .
```

In an SFTP client, enter the address and port shown on the reader and open
`/mnt/ext1/` for internal storage. With `scp`, add `-r` for directories and
`-i ~/.ssh/pocketbook` if you use a separate key. OpenSSH's `-O` option still
selects the legacy SCP protocol. Transfers use the launching account’s file
permissions.

### SSH password

Use **SSH → Settings → Password / Key or password → Set password**, or run the host tool
while the reader is mounted over USB:

```sh
python3 tools/set-password.py /path/to/reader/system/share/easy-connect/state
```

The tool prompts twice and writes a salted PBKDF2-HMAC-SHA256 verifier, not the
plaintext password. Set `auth=password` for password-only access or `auth=both`
for password **or** public-key access. `both` requires a nonempty `authorized_keys`
file too. Keys/passwords are copied at service startup: stop and restart services
after changing, resetting or revoking credentials. Missing/corrupt password files
never fall back to firmware account authentication.

### FTP as the current user

```sh
python3 tools/set-password.py /path/to/reader/system/share/easy-connect/state --service ftp
```

Leave `ftp_user=current` (also the default). It resolves to the account launching
Easy Connect, with no account switching or privileged operations. Existing
configurations with `ftp_user=reader` work if that is the launching account;
otherwise change them to `current`. The account must have a non-root UID.
The default `ftp_auth=password` uses the account shown on the device screen and
the separate FTP password. Set it in **FTP → Settings → Password → Set password** or with
the host tool above. The default control port is **2121**; passive data ports are
**50000–50009**. Active-mode FTP is disabled.
Plain FTP sends passwords and file contents unencrypted; use it on a trusted LAN.
macOS Finder mounts FTP connections read-only. Use an FTP client with upload
support to create, upload, rename or delete files.

**FTP → Settings → No password** saves `ftp_auth=anonymous`. Clients log in as `anonymous`
(or `ftp`) without an application password. No password file is required. This
mode explicitly permits listing, downloads, uploads, rename, deletion and directory
creation under the same OS account permissions. Anyone who can reach the FTP port
can use these operations; choose this mode only when that access is intended.
Switching back to Password retains the existing password verifier.

In normal-user mode, `ftp_root`, initially `/mnt/ext1`, is the **starting
directory, not a jail**. FTP clients can leave it and access any file readable or
writable by that account, just as they can through SSH. Files remain subject to
the OS account's permissions. Upload, download, rename, delete and directory
creation are supported. Use this mode for a trusted owner of the reader.

The rootless adapter enables authenticated local login in vsftpd's existing
single-process mode. It validates the launching UID and the separate Easy Connect
password, without PAM, system passwords, setuid or chroot. Named login is disabled
in anonymous mode, and anonymous login is disabled in password mode.
The upstream post-login seccomp policy cannot support this pre-login
password verification, so rootless sessions do not use that filter. Upstream
vsftpd 3.0.5 has no ARM seccomp filter in any case.

If Easy Connect is explicitly launched as root, set `ftp_user` to an existing
non-root account. That optional mode retains vsftpd's two-process model and
chroot confinement, including writable chroot support for reader storage; it is
not covered by the rootless transfer tests.

## Command-line usage

```sh
easy-connect --root /absolute/application/folder doctor
easy-connect --root /absolute/application/folder serve ssh
easy-connect --root /absolute/application/folder serve ftp
easy-connect --root /absolute/application/folder serve web
easy-connect --root /absolute/application/folder serve both
easy-connect --root /absolute/application/folder fingerprint
```

`serve` stays in the foreground; Ctrl-C stops it. Starting `both` is transactional:
if either service fails, both stop. Only one controller instance per UID may run.
`doctor` reports UID/GID, account/shell, network addresses, PTY availability,
storage information, daemon presence, FTP account and confinement mode. The device screen
can export `diagnostics.txt`; the launcher records startup output in `ui.log`.
Service logs live in the reported private `/tmp/easy-connect-UID/session.*/`
directory. They survive service shutdown for diagnosis and disappear on reboot.
Logs currently have no size cap; prolonged debug use needs free-space monitoring.

On Linux, each daemon has its own supervisor and child-subreaper to adopt and
terminate its session descendants independently on normal shutdown. Supervisors
and listeners receive parent-death signals. Abrupt process/kernel failure is not
a guarantee of session cleanup.
On macOS only process-group cleanup is available; detached interactive session
cleanup is a Linux/device acceptance test.

## Credential storage

Runtime copies require an owned Unix directory with mode 0700 and files with
mode 0600. A small Dropbear patch stops ancestor permission checks at the explicitly
selected, validated private key directory; file/owner/mode checks remain enabled.
This lets the runtime live under `/tmp` without broadly disabling key checks.

Persistent `state/` may be on FAT storage, where Unix permissions do not provide
protection. Anyone with USB access or the same device account may read/change
the stored server key and password verifier. Keep the FTP shared root away from
credentials if access should be narrower than full reader administration.
`state_dir` may point to an existing suitable persistent directory discovered
during device diagnostics. This version does not encrypt secrets at rest.

## TODO

### Remaining device acceptance

The shared build records software evidence for the five pinned runtimes. Each
reader still needs physical checks for touch and keyboard input, rotation,
firmware scanner integration, launch account/permissions, SSH shell and PTY,
password/key persistence, FTP ownership, independent service Stop, suspend,
Wi-Fi reconnection, cover events and USB transitions. Record model, exact
firmware and diagnostics; do not infer hardware support from an emulator result.

### Follow-up features

- [ ] Add on-device SSH public-key import.
- [ ] Add network lifecycle controls based on the device validation results.
- [ ] Bound service log size and retention.

## Sources and license

New project code is GPL-2.0-or-later. See `LICENSE`. Dropbear and the bundled
OpenSSH SFTP server retain their upstream license notices. vsftpd is GPL v2.
Build adapters are in `tools/dependencies.py` and `adapters/password.h`. Source
archive versions and hashes are in `dependencies.json`.
The application-specific password adapter keeps each daemon's protocol handling
and the controller restricts SSH to the launching UID.

- [Dropbear upstream](https://github.com/mkj/dropbear)
- [OpenSSH portable upstream](https://www.openssh.com/portable.html)
- [vsftpd upstream](https://security.appspot.com/vsftpd.html)
- [vsftpd rootless restrictions](https://security.appspot.com/vsftpd/vsftpd_conf.html)
