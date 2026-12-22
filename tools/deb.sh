#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
binary=${1:-build/Near}
dest=$(mktemp -d)
chmod 755 "$dest"
trap 'rm -rf "$dest"' EXIT
mkdir -p "$dest/DEBIAN" "$dest/usr/share/doc/near-chat"
install -Dm755 "$binary" "$dest/usr/bin/near-chat"
install -Dm644 packaging/linux/near-chat.desktop "$dest/etc/xdg/autostart/near-chat.desktop"
install -Dm644 packaging/linux/near.desktop "$dest/usr/share/applications/near.desktop"
install -Dm644 packaging/linux/near-chat.svg "$dest/usr/share/icons/hicolor/scalable/apps/near-chat.svg"
cp -r licenses "$dest/usr/share/doc/near-chat/"
cat >"$dest/DEBIAN/control" <<CONTROL
Package: near-chat
Version: 0.6.25
Architecture: amd64
Maintainer: Near project <near@example.invalid>
Depends: libc6 (>= 2.35), libqt6widgets6 (>= 6.2), libqt6network6 (>= 6.2), qt6-qpa-plugins, libqt6svg6, qt6-gtk-platformtheme, libsecret-tools
Recommends: adb
Description: Encrypted LAN group chat and on-demand file transfer
CONTROL
dpkg-deb -Zgzip --root-owner-group --build "$dest" build/Near-Ubuntu-amd64.deb
