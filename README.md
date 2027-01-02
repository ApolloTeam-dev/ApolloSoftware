# ApolloSoftware
Master repository for all current and legacy releases of Apollo specific drivers, tools and libraries 

Install and update with **ApolloUpdate** (`Tools/ApolloUpdate`). To get it
the first time, download the program from this fixed address and start it
- no LhA needed: its first start installs it into SYS:Tools, icon and all,
and from then on it keeps itself up to date:

    https://apolloupdate.com/ApolloUpdate

No network on the Amiga (a new install, a broken TCP/IP stack)? Take the
**Offline Kit** from the web page (Offline Archive, `ApolloUpdate-Offline.zip`)
on a PC or Mac, unzip it onto an SD card or USB stick and start ApolloUpdate
from there: it brings its icon and installs from the ApolloSoftware-Offline
drawer beside it - MUI too, when the Amiga has none. ApolloUpdate also reads
the zip itself, copied onto the card as it is.

With an Amiga browser (IBrowse, AWeb, NetSurf) or from the Shell, e.g.
`curl -o RAM:ApolloUpdate https://apolloupdate.com/ApolloUpdate`. The same
address also works over plain `http://`, for a tool on an Amiga without
AmiSSL yet.

The library as a web page for Amiga browsers (IBrowse, AWeb, NetSurf), with
the same download: https://apolloteam-dev.github.io/ApolloSoftware/

Software for members of [Apollo-Vampire-Lair](https://ko-fi.com/apollovampirelair)
is in the separate ApolloSoftware-AVL repository; ApolloUpdate shows it to members.

## Folder Convention

Level-1 = Category (Drivers, FileSystems, Libraries, Resources, Tools, Utilities, Icons, Cores, ROM, ...)

Level-2 = Name (Official name of the Apollo Software title)

Level-3 = Version (Official version -no spaces- example: 1.0e or 26.9R1).
A version ending in `-beta` (lower case, e.g. `12556E-beta`) is a **beta**;
any other is a **release**. ApolloUpdate shows betas only with its Beta
switch on. The version decides what is newest - the `-beta` suffix is left
out of the comparison, and of two equal versions the release wins
(`1.2` is newer than `1.2-beta`). The overviews show the newest **Release**
and the newest **Beta** (when it is newer than that release, else "-").
The ROM uses `Rx.y-RCz` (major, minor, release candidate): numbers
compare as numbers, and a release candidate `-RC<n>` is older than its
release (`R9.6-RC05` < `R9.6-RC06` < `R9.6` < `R9.7-RC01`).

Level-4 = Deployment (Folder structure for copy to SYS: by ApolloUpdate)

Example (single file):
- Tools/ApolloMap/Info
- Tools/ApolloMap/2.30/C/ApolloMap

Example (multiple files):
- Tools/ApolloExplorer/Info
- Tools/ApolloExplorer/1.4.0/C/ApolloExplorerSrv
- Tools/ApolloExplorer/1.4.0/C/ApolloExplorerTool
- Tools/ApolloExplorer/1.4.0/Tools/ApolloExplorer
- Tools/ApolloExplorer/1.4.0/Tools/ApolloExplorer.info

### The OSes

There are four OSes: **ApolloOS-R9.6**, **ApolloOS-R10**, **AmigaOS** and
**OtherOS** (an AmigaOS with its own places for software). ApolloUpdate
tells the two ApolloOS lines apart by the release name in the running ROM
("AOSV" at $F800A0): R9.9-RCxx (the R10 port) and R10 or newer are
ApolloOS-R10, anything older (R9.6-RCxx, or a ROM without a release name,
such as R9.5) is ApolloOS-R9.6.

### Files for one OS

A release can hold a drawer named after an OS (`ApolloOS-R9.6/`,
`ApolloOS-R10/`, `AmigaOS/`, `OtherOS/`), with that OS's own SYS: tree. That OS installs only what is in
its drawer; the other OSes install what is outside the OS drawers. OtherOS
(an AmigaOS with its own places for software) keeps RiVA in
SYS:Utilities, not in SYS:Tools:

- Tools/RiVA/0.63R4/Tools/RiVA - ApolloOS-R9.6 and AmigaOS
- Tools/RiVA/0.63R4/OtherOS/Utilities/RiVA - OtherOS

An OS drawer is only for an OS the release is for (`OS.<release>`), and it
may hold startup fragments (`OtherOS/S/User-Startup/<Name>`) but no ROM
modules. The web page has a download per OS drawer
(`RiVA-0.63R4-OtherOS.lha`).

Releases are normally added with the
[ApolloSoftware-Manager](https://apolloupdate.com/manager), which opens a
pull request that a Maintainer merges. After the OS step (the OSes the
release is for), its Files step shows:

```
OS: [*ApolloOS-R9.6*] [ApolloOS-R10] [AmigaOS] [OtherOS]   the ticked OSes, the first selected
[x] Same as ApolloOS-R9.6                  for any OS but the first
[ Set Folder | Choose Files | Choose Folder | Choose ZIP ]
SYS: [Libs]/icon.library  38 KB  x         the files of the selected OS
```

- The first OS's files go outside the OS drawers.
- Another OS is **Same as** the first (it installs the same files), or gets
  files of its own in its OS drawer and then installs only those. Ticking
  **Same as** discards that OS's files, after a warning.
- **Set Folder** sets the SYS: drawer (default SYS:Tools) for chosen files
  whose name gives no drawer (`.library`: Libs, `.device`: Devs, ...) and
  that the release before did not have elsewhere. Choose Folder and Choose
  ZIP keep the paths they contain; a path that does not start in a SYS:
  drawer goes below the Set Folder drawer (`ApolloAMP+FE/Radio/x` ->
  `Tools/ApolloAMP+FE/Radio/x`).
- **ROM Module** puts the one file into the `EXP/` (or `ROM/`) drawer: built
  into that ROM, never copied to SYS:. The ROM choice shows only when it is
  ticked.

### S:User-Startup and S:Startup-Sequence

A release never holds the shared startup scripts themselves. It adds its
lines to them with a **fragment** named after the Name:

- `S/User-Startup/<Name>`: lines for S:User-Startup
- `S/Startup-Sequence/<Name>`: lines for S:Startup-Sequence (only when
  they cannot wait for S:User-Startup)

A fragment holds one or more blocks, each named `<Name>` or
`<Name> <more>`:

```
;BEGIN MUI
if exists "SYS:System/MUI"
   assign MUI: "SYS:System/MUI"
endif
;END MUI
```

ApolloUpdate does not copy a fragment to SYS:. It merges each block into
the script, once all the other files of the release are installed:

- A block that is already in the script (same `;BEGIN`/`;END` name) is
  replaced where it is.
- A new block goes at the end of S:User-Startup. In S:Startup-Sequence it
  goes before the lines that run S:User-Startup (else before `LoadWB` or
  `EndCLI`).
- The rest of the script stays as it is. When nothing changes, nothing is
  written. Otherwise the previous script is kept as `S:User-Startup.bak`
  (or `S:Startup-Sequence.bak`).

Example: `Libraries/MUI/5.0/S/User-Startup/MUI`, with the block `MUI`.

### The Info file

Each Name folder holds one text file `Info`, `KEY=VALUE` per line, `;`
starts a comment:

```
OS.1.1=AmigaOS,OtherOS
MANAGED=Yes
MINCORE=11000
MINCORE.1.0e=10900
DESCRIPTION=One line of text, shown in the bubble help of ApolloUpdate.
```

| Key | |
|---|---|
| `OS.<release>` | the OSes of one release, when it is not for all four: one or more of `ApolloOS-R9.6`, `ApolloOS-R10`, `AmigaOS` and `OtherOS`, comma separated (no other names). Without it a release is for every OS. A Name is for the OSes of its releases, and each OS gets the newest release that is for it: `OS.20.1.7190=AmigaOS,OtherOS` keeps ApolloOS-R9.6 and ApolloOS-R10 on the release before 20.1.7190. Not for Cores and ROM (both for every OS) |
| `MANAGED` | `Yes` when ApolloTeam (or one of its members) maintains it, else `No`; required. The Manager's "Managed by ApolloTeam" tick, its Apollo column (from `ApolloSoftware.index`). Who and where is kept in the team's ApolloSoftware-Sources, never here |
| `MINCORE` | the lowest Apollo core it runs on (core number); ApolloUpdate shows the entry in blue and does not install it on an older core |
| `MINCORE.<release>` | the same for one release, overrides `MINCORE` |
| `DESCRIPTION` | one line, at most 100 characters (the check refuses a longer one); ApolloUpdate wraps it at about 48 characters per line, `\n` forces a break. Plain ASCII: typographic quotes and accents are converted |

Leave a value empty when unknown. On every push a GitHub workflow checks the
layout and the `Info` files, and writes the table below and
`ApolloSoftware.index`, the file ApolloUpdate reads (do not edit it).
A new Name without an `Info` gets one from the workflow (every OS).
Check it and fill in the rest.

### Cores and ROM

Two kinds of image are flashed, not copied to SYS:

| Category / Name | OS | Release holds | ApolloUpdate keeps it in | Flashed by |
|---|---|---|---|---|
| `Cores/<core>` | all | the core (FPGA logic), one file | `S:ApolloUpdate/Cores/` | ApolloFlash |
| `ROM/ROM` | all | `ROM` (the 1MB Kickstart ROM: main ROM at $F80000, extended at $E00000; flash $750000-$7FFFFF, NOVA packed) and `ROM-Modules` | `S:ApolloUpdate/ROM/` | ApolloFlash |
| `ROM/EXP` | all | `EXP` (the 256KB Expansion ROM at $F00000; flash $710000-$74FFFF, NOVA packed) and `ROM-Modules` | `S:ApolloUpdate/EXP/` | ApolloExpROM |

The names say which ROM space of the V4 an image fills, not which OS
uses it: the **ROM** (the regular Commodore main and extended ROM ranges)
holds a Kickstart of ApolloOS or of AmigaOS, the **EXP** (Expansion ROM) is
used by AmigaOS now and by ApolloOS later. Both are for every OS, as
the core is (a V4 boots either, and a core flash overwrites both), so
ApolloUpdate always lists them together, whatever OS runs.

`ROM-Modules` in a ROM release says which modules, in which version, make
up that ROM - **in ROM order** (the order matters, as in a Remus build
list), one `Category/Name/Version` per line. The ApolloSoftware-Manager
writes it: in the Files step of a ROM release you pick the modules and put
them in order.

```
; EXP 48.00 - its modules in ROM order (the order matters)
Libraries/68040.library/40.2
Libraries/680x0.library/40.1
...
Drivers/sagasd.device/2.41
```

The modules themselves are ordinary entries in their own category
(Drivers, FileSystems, Libraries, Resources, ...) with their own versions.
A module's file sits in an `EXP/` (or `ROM/`) drawer of its
release, e.g. `Drivers/sagasd.device/2.41/EXP/sagasd.device`: such
files are only built into the ROM, never copied to SYS:. The EXP's
header (ROM id and version) is made from the ROM's version, not listed.
Where an ApolloOS and an AmigaOS module would have the same Name, they get
the suffix `-ApolloOS` / `-AmigaOS` (and `-OtherOS` for an OtherOS one).

**The EXP is built by the ApolloSoftware-Manager**, not by Remus: in
the Files step of a new EXP version it links the modules of the list,
in that order, and shows the result (each module's address and size, the
room left, a test image to download). The version given in the wizard goes
into the ROM header, so an EXP version is `<number>.<number>` (48.01:
version 48, revision 1). The header jumps back with `JMP (A5)` (`$4ED5`),
which Remus does not accept: Remus images had `JMP $F80152`, patched before
flashing. The builder, `.github/scripts/romlink.py` (and its JavaScript
twin in the Manager), gives byte for byte what Remus 1.81 gives, but for
that jump and so the checksum;
on every push the check rebuilds each EXP release from its
`ROM-Modules` and refuses an image that differs.

The ROM release still holds an image compiled elsewhere (the
ApolloOS-Port project) next to its `ROM-Modules`.

The workflow checks that every `ROM-Modules` line names an existing release
with its file in the ROM's drawer, each module once (its OSes do not
matter: a module is only built into the ROM); the image sizes (ROM 1MB, EXP at most 256KB, and at most 256KB packed); and that an EXP
image is exactly what its `ROM-Modules` builds. A ROM module is one file in
its release's `EXP/` (`ROM/`) drawer.

Before it copies, ApolloUpdate deletes whatever is already in its drawer in
`S:ApolloUpdate`, so the drawer only holds what was just installed. Then
it starts the flash tool (for now, a requester shows what would be flashed).

## ApolloOS and ApolloROM: ApolloOS updates

From ApolloOS R10 10.0.0 on, ApolloUpdate also updates the native ApolloOS
parts: the files the ApolloOS-R10-Dev build compiles, and its ROM. The
software ApolloOS ships (the other categories) and the EXP are updated as
before. The versions are `major.minor.patch`, and each is one folder
whose files are copied 1:1 to SYS:, like a release of any other entry:

```
ApolloOS/10/                   10.0.0  the complete tree (C/, Libs/, ...)
ApolloOS/10/10.0/10.0.1/       10.0.1  the files changed since 10.0.0
ApolloOS/10/10.0/10.0.2/       10.0.2  the files changed since 10.0.1
ApolloOS/10/10.1/              10.1.0  the files changed since 10.0.0
ApolloOS/10/10.1/10.1.1/       10.1.1  the files changed since 10.1.0
ApolloOS/11/                   11.0.0  the files changed since 10.0.0
ApolloROM/<the same folders>/  ROM + ROM-Modules, only for a version whose ROM changed
```

- A minor rolls up every patch of the minor before it, a major every
  version of the major before it. ApolloUpdate applies what a V4 lacks
  oldest first: majors, then minors, then patches. It only adds and
  replaces files, it never deletes one.
- Only the newest version may be a beta (`10.1.1-beta`), shown with the
  Beta switch. Approved, it loses `-beta`; not approved, it is removed and
  the next number is made, so numbers can be missing.
- A released version never changes. The pull request check refuses it,
  and a beta that changes in place.
- `ApolloOS/Info`: `MANAGED`, `DESCRIPTION`, `MINCORE.<version>`.
- A version's Readme is its only file in the `S/ApolloUpdate` drawer:
  `S/ApolloUpdate/10/10.1/10.1.1/Readme-ApolloOS-R10.1.1.txt` (and its
  icon); ApolloUpdate puts it on the Workbench. An update never changes
  the user's own files S:Startup-Sequence, S:User-Startup and SYS:.backdrop
  (the left-out icons): the Readme says what to change.
- The ROM's release name (`AOSV` at $F800A0) is `R<version>`, with
  `-beta` for a beta. `ROM-Modules` lists the ROM's modules in ROM order,
  one `<module> <version>` per line: the version the module last changed
  in (`exec.library 10.1.0`).
- `ROM/ROM` keeps the ApolloOS R9.6 ROMs.

The versions are made by the ApolloOS-R10-Dev build (`make os-package`),
never by hand, and come as pull requests.

## Releases

<!-- releases:start -->
<!-- Generated by .github/scripts/releases.py on every push - do not edit by hand. -->

| Category | Name | Release | Beta | ApolloOS-R9.6 | ApolloOS-R10 | AmigaOS | OtherOS | Minimal Core | Description |
|---|---|---|---|:-:|:-:|:-:|:-:|---|---|
| Cores | FireBird-Core | **11350** | 12205-beta | ✓ | ✓ | ✓ | ✓ |  | FireBird Core |
| Cores | IceDrake-Core | **11385** | 12856-beta | ✓ | ✓ | ✓ | ✓ |  | IceDrake Core |
| Cores | MantiCore-Core | **11350** | 12001-beta | ✓ | ✓ | ✓ | ✓ |  | MantiCore Core |
| Cores | StandAlone-Core | **11350** | 13067-beta | ✓ | ✓ | ✓ | ✓ |  | StandAlone Core |
| Cores | UniCorn-Core | **12001** | 13083-beta | ✓ | ✓ | ✓ | ✓ |  | UniCorn Core |
| ROM | EXP | **48.02** | 48.30-beta | ✓ | ✓ | ✓ | ✓ | 13017 | AmigaOS Expansion ROM ($F0): the Apollo drivers, filesystems and resources for all AmigaOS releases |
| ROM | ROM | **R9.6-RC06** | R9.9-RC05-beta | ✓ | ✓ | ✓ | ✓ |  | ApolloOS Kickstart ROM, 1MB: main ($F8) and extended ($E0) ROM |
| Resources | apollo.resource | **-** | 45.6-beta |  |  | ✓ | ✓ | 13108 |  |
| Resources | processor.resource | **44.4** | 44.7-beta |  |  | ✓ | ✓ |  | processor.resource |
| Resources | vampire.resource | **45.3** | 45.5-beta |  |  | ✓ | ✓ |  | vampire.resource |
| Drivers | apollogfx.card | **-** | 2.3-beta |  |  | ✓ | ✓ | 13108 |  |
| Drivers | arne.audio | **4.50** | - | ✓ | ✓ | ✓ | ✓ |  | AHI Audio Driver |
| Drivers | cd.device | **40.29** | - |  |  | ✓ | ✓ |  | CD32-Driver |
| Drivers | Keymaps | **1.0** | - | ✓ |  | ✓ |  |  | Keyboard Configurations |
| Drivers | lwIP | **1.9** | - |  |  | ✓ |  |  | TCP/IP Stack, one network interface at a time |
| Drivers | Neptune | **-** | 6.5.1-beta |  | ✓ |  |  | 12991 | USB stack for sticks, mice and keyboards. Needs v4usb.device; restart after installing |
| Drivers | sagagfx.hidd | **1.0** | - | ✓ |  |  |  | 12000 | CyberGraphics RTG Driver |
| Drivers | sagasd.device | **2.41** (ApolloOS-R9.6: -, beta 2.51-beta; ApolloOS-R10: -, beta 2.51-beta) | 2.51-beta | ✓ | ✓ | ✓ | ✓ | 12000 | SD-Card Driver |
| Drivers | scsi.device | **48.13** (ApolloOS-R9.6: -, beta 48.19-beta; ApolloOS-R10: -, beta 48.19-beta) | 48.19-beta | ✓ | ✓ | ✓ | ✓ | 12500 | IDE Driver for AmigaOS (ALL) and ApolloOS (R10+) |
| Drivers | v4net.device | **3.2** | 3.5-beta | ✓ | ✓ | ✓ | ✓ | 12000 | Network Interface Driver |
| Drivers | v4usb.device | **-** | 1.1-beta | ✓ | ✓ | ✓ | ✓ | 13097 |  |
| Drivers | vampiregfx.card | **1.61** | 2.2-beta |  |  | ✓ | ✓ | 12979 | Picasso 96 RTG Driver |
| Libraries | 68040.library | **40.2** | 40.6-beta |  |  | ✓ | ✓ |  | 68040.library for the AC68080 |
| Libraries | 680x0.library | **40.1** | - |  |  | ✓ | ✓ |  | 680x0.library, Apollo AC68080 support |
| Libraries | AmiSSL | **5.27** | 6.2-beta | ✓ | ✓ | ✓ |  |  | AmiSSL 5.27 - OpenSSL 3.6 as a shared library: TLS/HTTPS for ApolloUpdate and network programs |
| Libraries | ApolloSupport | **-** | 40.58-beta |  |  | ✓ | ✓ |  |  |
| Libraries | i2c.library | **40.0** | - | ✓ | ✓ | ✓ | ✓ |  | I2C Chip Library |
| Libraries | icon.library | **46.4.607** | - | ✓ | ✓ | ✓ |  |  |  |
| Libraries | IX-Libraries | **80.2** | - | ✓ | ✓ | ✓ |  |  | ixemul.library and ixnet.library 80.2: BSD/Unix runtime for ported Unix programs (68060 FPU build) |
| Libraries | maggie.library | **4.0** | 5.1-beta | ✓ | ✓ | ✓ | ✓ |  | Maggie 3DFX API library |
| Libraries | mpega.library | **2.6.3** | - | ✓ | ✓ | ✓ | ✓ |  | MPEG audio decoder library (libmad, 68080) |
| Libraries | MUI | **5.0** | - | ✓ |  | ✓ |  |  | MUI 5.0 - Magic User Interface, the GUI system ApolloUpdate and many programs use |
| Libraries | ptable.library | **2.0** | 3.1-beta | ✓ | ✓ | ✓ | ✓ |  | ptable.library is part of fat95 (4.0+) filesystem |
| Libraries | VampireSupport | **40.50** | 40.57-beta |  |  | ✓ | ✓ | 13018 | Vampire support: V4 chip/fast RAM, FPU |
| FileSystems | exfat-handler | **1.11** (ApolloOS-R9.6: -, beta 1.15-beta; ApolloOS-R10: -, beta 1.15-beta) | 1.15-beta | ✓ | ✓ | ✓ | ✓ |  | Ex-FAT Filesystem |
| FileSystems | fat95 | **4.0** | 6.0-beta |  |  | ✓ | ✓ |  | FAT Filesystem |
| FileSystems | ODFileSystem | **0.8.0** | - |  |  | ✓ | ✓ |  | CD (ISO9660) Filesystem |
| FileSystems | pfs3aio | **-** | 3.2-RC10-beta | ✓ | ✓ | ✓ | ✓ |  | PFS3 All-In-One Filesystem (L:pfs3aio) with C:pfsdoctor |
| Tools | Amelinium | **2.2.2** | - | ✓ | ✓ | ✓ |  |  | Amelinium web browser: tabs, JavaScript, HTTPS via AmiSSL, PDF, MP4 video, ARexx (68080 build) |
| Tools | AmiFXP | **0.1** | - |  | ✓ |  |  |  | AmiFXP: two-panel FTP, FTPS, SFTP and FXP client (MUI), needs AmiSSL 5 for FTPS/SFTP |
| Tools | AmiPlexAMP | **0.54** | - | ✓ | ✓ | ✓ |  |  | Plex Audio Client |
| Tools | ApolloAMP | **26.12R2** | 27.1A0-beta | ✓ | ✓ | ✓ |  |  | SAGA Audioplayer |
| Tools | ApolloControl | **2.21** | 2.26-beta | ✓ | ✓ | ✓ | ✓ |  | Apollo V4 Settings |
| Tools | ApolloExpROM | **1.1** | 1.3-beta | ✓ |  | ✓ | ✓ | 12500 | Flash/Dump Expansion ROM ($F0) |
| Tools | ApolloFlash | **2.31** | - | ✓ | ✓ | ✓ | ✓ |  | Flash Core or ROM |
| Tools | ApolloFloppy | **1.3** | - | ✓ | ✓ | ✓ |  |  | Apollo Virtual Floppy Loader |
| Tools | ApolloMap | **2.31** | - | ✓ | ✓ | ✓ | ✓ |  | Map ROM (SoftKick) |
| Tools | ApolloMon | **1.0e** | - | ✓ |  | ✓ |  |  | CPU Monitoring Widget |
| Tools | ApolloPacks | **-** | 0.5-beta |  | ✓ |  |  | 12969 | Pack manager: download, update and remove the Apollo packs with games, demos, music and more |
| Tools | ApolloPDF | **-** | 0.1-beta |  | ✓ |  |  |  | ApolloPDF: fast PDF, XPS, EPUB and CBZ viewer for ApolloOS R10 (MuPDF, 68080 build) |
| Tools | ApolloPOVRay | **-** | 0.4-beta |  | ✓ |  |  | 13035 | Ray tracer with a MUI window: unofficial version of POV-Ray 3.6.1 for the 68080 |
| Tools | ApolloRadio | **-** | 1.2-beta | ✓ | ✓ | ✓ | ✓ |  | Internet radio with MUI: MP3 and AAC stations, search, favourites, spectrum analyser, ARexx |
| Tools | ApolloSID | **-** | 1.3-beta |  | ✓ |  |  |  | C64 SID music player with reSID emulation, playlist and ARexx |
| Tools | ApolloUpdate | **0.146** | - | ✓ | ✓ | ✓ | ✓ |  | Apollo Update Manager for ApolloOS and AmigaOS |
| Tools | ApolloView | **-** | 1.4-beta |  | ✓ |  |  | 12969 | Fast picture viewer: thumbnails in five sizes, full screen and slideshow |
| Tools | ApolloVNC | **26.6R1** | 27.1A41-beta | ✓ | ✓ | ✓ |  |  | Fast & Easy Remote VNC Application |
| Tools | ApolloWHDSet | **0.3.3** | - | ✓ | ✓ | ✓ |  |  | Set SAGA Display ToolTypes |
| Tools | ApolloWheel | **0.1i** | 0.1j-beta | ✓ | ✓ | ✓ |  |  | Apollo MouseWheel Driver |
| Tools | DOpusUltimate | **1.4** | 1.6.4-beta |  | ✓ |  |  |  | DOpus Ultimate by tommysammy: two-lister file manager in 68080 assembly, ApolloOS edition |
| Tools | GiggleDisk | **1.23** | - | ✓ |  | ✓ | ✓ |  | RDB Mountlist Creator |
| Tools | i2clock | **0.7** | - | ✓ | ✓ | ✓ | ✓ |  | Load/Save date & time to RTC |
| Tools | iGame | **2.6.0R3** | - |  | ✓ | ✓ |  |  | iGame: front end to find and start WHDLoad games and demos (R10: 68080, AmigaOS: 68040 build, GPL-3) |
| Tools | UAEMap | **1.5** | - | ✓ |  | ✓ | ✓ |  | Map ROM on UAE (counterpart of ApolloMap) |
| Tools | UTube | **-** | 0.9.1-beta |  | ✓ |  |  | 12969 | Video player: H.264 films from open sites and disk. Was ApolloTube. Needs ApolloOS 9.9.14+ |
| Tools | VaMP3 | **1.1** | 1.11-beta | ✓ | ✓ | ✓ |  |  | MUI MP3 Player |
| Tools | WHDLoad | **21.0.7281** (ApolloOS-R9.6: 19.2.6915) | - | ✓ | ✓ | ✓ |  |  | Amiga game retro-installation software launcher. |
| Tools | WHDLoadWrapper | **0.20** | 0.20-Quiet-beta | ✓ | ✓ | ✓ |  |  | WHDLoadWrapper keeps WHDLoad Up-To-Date |
| Icons | def_SDROM | **1.0** | - | ✓ | ✓ | ✓ |  |  | Default SD-Card Icon |

68 items: 45 for ApolloOS-R9.6, 48 for ApolloOS-R10, 58 for AmigaOS, 39 for OtherOS.
<!-- releases:end -->
