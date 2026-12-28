#!/bin/bash
set -e

TAG="$1"
ARCH="$2"

RPM_VERSION="${TAG#v}"
RPM_VERSION="${RPM_VERSION#V}"
#RPM Version and Release fields both reject '-'
RPM_VERSION="${RPM_VERSION//-/_}"

# rpm and this project name arches differently from the amd64/arm64 used elsewhere.
RPM_ARCH=$([[ "$ARCH" == "amd64" ]] && echo "x86_64" || echo "aarch64")

SRC_DIR="$PWD/linux-$ARCH"
DIST="$(cd "$(dirname "$0")/../dist/linux" && pwd)"
[ -x "$SRC_DIR/thronectl" ] || { echo "$SRC_DIR has no thronectl" >&2; exit 1; }

# Every library a packed ELF file links that the package does not carry, as the soname capability Fedora, RHEL and
# openSUSE all provide under their own package names. glibc's libraries come with the floor below, and the GTK theme
# plugin stays optional: Qt skips it where GTK is missing.
DEPENDS="Requires: ca-certificates"
for lib in $( (find "$SRC_DIR" -type f ! -name OwnBox.debug ! -name libqgtk3.so -exec readelf -d -W {} + 2>/dev/null || true) \
    | sed -n 's/.*(NEEDED).*\[\(.*\)\]$/\1/p' | sort -u); do
    case "$lib" in ld-linux* | libc.so.* | libm.so.* | libdl.so.* | libpthread.so.* | librt.so.* | libresolv.so.* | libutil.so.*) continue ;; esac
    [ -e "$SRC_DIR/usr/lib/$lib" ] || DEPENDS+=$'\n'"Requires: $lib()(64bit)"
done

# AutoReqProv is off, so the glibc floor comes from the highest GLIBC_ symbol version any packed ELF file needs (readelf
# skips the rest).
GLIBC_NEED=$( (find "$SRC_DIR" -type f ! -name OwnBox.debug -exec readelf -V -W {} + 2>/dev/null || true) \
    | { grep -o 'GLIBC_[0-9][0-9.]*' || true; } | sed 's/^GLIBC_//' | sort -Vu | tail -n1)
if [ -n "$GLIBC_NEED" ]; then
    DEPENDS="Requires: glibc >= $GLIBC_NEED
$DEPENDS"
fi

# Private work dir so pack_release.sh can build every package concurrently.
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS}

cat >"$WORK/OwnBox.desktop" <<-EOF
[Desktop Entry]
Name=OwnBox
Comment=Qt based cross-platform GUI proxy configuration manager (backend: sing-box)
Exec=sh -c "PATH=/opt/OwnBox:\$PATH /opt/OwnBox/OwnBox -appdata"
Icon=/opt/OwnBox/OwnBox.png
Terminal=false
Type=Application
Categories=Network;Application;
EOF

# Scriptlets: POSIX sh, never fail the transaction, never enable or start ownbox.service or ownbox-web.service, and
# touch systemd only when it is running (not in a chroot or container). On upgrade the new %post runs after the new
# files are in place.
cat >"$WORK/OwnBox.spec" <<-EOF
Name: ownbox
Version: ${RPM_VERSION}
Release: 1
Summary: Qt based cross-platform GUI proxy configuration manager (backend: sing-box)
License: GPL-3.0-or-later
# rpm's own dependency generator couldn't be trusted when packing the other arch; the script lists them instead.
AutoReqProv: no
%define debug_package %{nil}
%define __os_install_post %{nil}
${DEPENDS}
Requires(post): desktop-file-utils
Requires(postun): desktop-file-utils

%description
Qt based cross-platform GUI proxy configuration manager (backend: sing-box).

%install
rm -rf %{buildroot}
mkdir -p %{buildroot}/opt/OwnBox
cp -a ${SRC_DIR}/. %{buildroot}/opt/OwnBox/
rm -f %{buildroot}/opt/OwnBox/OwnBox.debug
mkdir -p %{buildroot}/usr/share/applications
cp ${WORK}/OwnBox.desktop %{buildroot}/usr/share/applications/OwnBox.desktop
mkdir -p %{buildroot}/usr/bin
ln -s /opt/OwnBox/thronectl %{buildroot}/usr/bin/thronectl
mkdir -p %{buildroot}/usr/lib/systemd/system %{buildroot}/etc/ownbox
install -m 0644 ${DIST}/ownbox.service %{buildroot}/usr/lib/systemd/system/ownbox.service
install -m 0644 ${DIST}/ownbox-web.service %{buildroot}/usr/lib/systemd/system/ownbox-web.service
install -m 0644 ${DIST}/ownbox.env %{buildroot}/etc/ownbox/ownbox.env
install -m 0644 ${DIST}/ownbox-web.env %{buildroot}/etc/ownbox/web.env

%files
/opt/OwnBox
/usr/bin/thronectl
/usr/share/applications/OwnBox.desktop
/usr/lib/systemd/system/ownbox.service
/usr/lib/systemd/system/ownbox-web.service
%dir /etc/ownbox
%config(noreplace) /etc/ownbox/ownbox.env
%config(noreplace) /etc/ownbox/web.env

%post
update-desktop-database >/dev/null 2>&1 || :
if [ -d /run/systemd/system ]; then
    systemctl daemon-reload >/dev/null 2>&1 || :
    if [ "\$1" -gt 1 ]; then
        systemctl try-restart ownbox.service ownbox-web.service >/dev/null 2>&1 || :
    fi
fi

%preun
if [ "\$1" -eq 0 ]; then
    if [ -d /run/systemd/system ]; then
        systemctl stop ownbox-web.service ownbox.service >/dev/null 2>&1 || :
    fi
    if command -v systemctl >/dev/null 2>&1; then
        systemctl --no-reload disable ownbox-web.service >/dev/null 2>&1 || :
        systemctl --no-reload disable ownbox.service >/dev/null 2>&1 || :
    fi
fi

%postun
update-desktop-database >/dev/null 2>&1 || :
if [ -d /run/systemd/system ]; then
    systemctl daemon-reload >/dev/null 2>&1 || :
fi
EOF

# zstd -19, which RHEL 8's rpm reads too; T0 lets rpm use one worker per core.
rpmbuild -bb \
  --define "_topdir $WORK" \
  --define "_binary_payload w19T0.zstdio" \
  --target "$RPM_ARCH" \
  "$WORK/OwnBox.spec"

mv "$WORK/RPMS/$RPM_ARCH/ownbox-${RPM_VERSION}-1.${RPM_ARCH}.rpm" "OwnBox-$TAG-fedora-$ARCH.rpm"
