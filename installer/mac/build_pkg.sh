#!/bin/bash
# Builds Recolor-macOS.pkg. Signs/notarizes only if the Apple secrets are provided (otherwise unsigned pkg:
# user must allow it once in Settings > Privacy & Security > "Open Anyway").
set -euo pipefail
STAGE=$(mktemp -d)
mkdir -p "$STAGE/Library/Audio/Plug-Ins/VST3" "$STAGE/Library/Audio/Plug-Ins/Components"
VST3=$(find build -type d -name "Recolor.vst3" | head -1)
AU=$(find build -type d -name "Recolor.component" | head -1)
cp -R "$VST3" "$STAGE/Library/Audio/Plug-Ins/VST3/"
[ -n "$AU" ] && cp -R "$AU" "$STAGE/Library/Audio/Plug-Ins/Components/"
pkgbuild --root "$STAGE" --identifier com.digitaldiva.recolor --version 0.1.0 --install-location / Recolor-unsigned.pkg
if [ -n "${INSTALLER_CERT:-}" ]; then
  echo "$INSTALLER_CERT" | base64 --decode > cert.p12
  security create-keychain -p ci ci.keychain
  security default-keychain -s ci.keychain
  security unlock-keychain -p ci ci.keychain
  security import cert.p12 -k ci.keychain -P "$CERT_PASSWORD" -T /usr/bin/productsign
  security set-key-partition-list -S apple-tool:,apple: -s -k ci ci.keychain
  ID=$(security find-identity -v ci.keychain | grep "Developer ID Installer" | head -1 | sed 's/.*"\(.*\)"/\1/')
  productsign --sign "$ID" Recolor-unsigned.pkg Recolor-macOS.pkg
  if [ -n "${APPLE_ID:-}" ]; then
    xcrun notarytool submit Recolor-macOS.pkg --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" --password "$APPLE_APP_PASSWORD" --wait
    xcrun stapler staple Recolor-macOS.pkg
  fi
else
  mv Recolor-unsigned.pkg Recolor-macOS.pkg
fi
