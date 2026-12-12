#!/usr/bin/env bash
# One-time setup: generates the android/ and ios/ folders with `flutter create`
# and adds the Bluetooth permissions both platforms need.
# Run from the app/ folder:  bash tool/setup_platforms.sh
set -euo pipefail
cd "$(dirname "$0")/.."

flutter create --platforms=android,ios --project-name card_dealer --org com.example.carddealer .

MANIFEST=android/app/src/main/AndroidManifest.xml
if ! grep -q BLUETOOTH_SCAN "$MANIFEST"; then
  python3 - "$MANIFEST" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
perms = '''    <uses-feature android:name="android.hardware.bluetooth_le" android:required="true" />
    <uses-permission android:name="android.permission.BLUETOOTH_SCAN" android:usesPermissionFlags="neverForLocation" />
    <uses-permission android:name="android.permission.BLUETOOTH_CONNECT" />
    <uses-permission android:name="android.permission.BLUETOOTH" android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.BLUETOOTH_ADMIN" android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.ACCESS_FINE_LOCATION" android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.ACCESS_COARSE_LOCATION" android:maxSdkVersion="28" />
'''
i = s.index('<application')
open(p, 'w').write(s[:i] + perms.lstrip() + '    ' + s[i:])
PY
  echo "Added Bluetooth permissions to $MANIFEST"
fi

PLIST=ios/Runner/Info.plist
if ! grep -q NSBluetoothAlwaysUsageDescription "$PLIST"; then
  python3 - "$PLIST" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
entry = '''<dict>
	<key>NSBluetoothAlwaysUsageDescription</key>
	<string>Bluetooth is used to control your card dealer.</string>'''
open(p, 'w').write(s.replace('<dict>', entry, 1))
PY
  echo "Added Bluetooth usage text to $PLIST"
fi

echo "Done. Plug in a phone and run: flutter run"
