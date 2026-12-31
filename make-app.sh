#!/bin/sh
# Monta dist/Visteon Studio.app com assinatura local (ad hoc).
set -eu
cd "$(dirname "$0")"
swift build -j 1 -c release --product VisteonStudio
app="dist/Visteon Studio.app/Contents"
mkdir -p "$app/MacOS"
sh tools/bundle-arm23.sh "$app"
sh tools/bundle-native23.sh "$app"
cp "$(swift build -c release --show-bin-path)/VisteonStudio" "$app/MacOS/VisteonStudio"
cat > "$app/Info.plist" <<'P'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.visteonstudio</string>
<key>CFBundleName</key><string>Visteon Studio</string>
<key>CFBundleExecutable</key><string>VisteonStudio</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.31.0</string>
<key>CFBundleDevelopmentRegion</key><string>pt_BR</string>
<key>CFBundleDocumentTypes</key><array><dict>
<key>CFBundleTypeName</key><string>Pacote de firmware</string>
<key>CFBundleTypeExtensions</key><array><string>tar</string></array>
<key>CFBundleTypeRole</key><string>Viewer</string>
<key>LSHandlerRank</key><string>None</string>
</dict></array>
<key>LSMinimumSystemVersion</key><string>14.0</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
P
codesign --force --sign - "dist/Visteon Studio.app"
echo "Pronto: dist/Visteon Studio.app"
