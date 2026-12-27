#!/bin/sh
# Monta dist/Visteon Studio B8 Fiel.app com assinatura local (ad hoc).
set -eu
cd "$(dirname "$0")"
swift build -c release --product VisteonStudio
app="dist/Visteon Studio B8 Fiel.app/Contents"
mkdir -p "$app/MacOS"
cp "$(swift build -c release --show-bin-path)/VisteonStudio" "$app/MacOS/VisteonStudio"
cat > "$app/Info.plist" <<'P'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.visteonstudio.b8.fiel</string>
<key>CFBundleName</key><string>Visteon Studio B8 Fiel</string>
<key>CFBundleExecutable</key><string>VisteonStudio</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.1.0</string>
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
codesign --force --sign - "dist/Visteon Studio B8 Fiel.app"
echo "Pronto: dist/Visteon Studio B8 Fiel.app"
