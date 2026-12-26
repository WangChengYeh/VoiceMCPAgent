#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ $(uname -s) != Darwin ]]; then
  echo 'iOS XCFramework requires macOS and Xcode.' >&2
  exit 1
fi
sdk=$(xcrun --sdk iphoneos --show-sdk-path)
xcrun --sdk iphonesimulator --show-sdk-path >/dev/null
export GOBIN="$PWD/build/tools"
export PATH="$GOBIN:$PATH"
mkdir -p "$GOBIN" dist
version=$(go list -m -f '{{.Version}}' golang.org/x/mobile)
go install "golang.org/x/mobile/cmd/gomobile@$version" "golang.org/x/mobile/cmd/gobind@$version"
gomobile bind -target=ios,iossimulator -iosversion=16.0 -o dist/VoiceMCPAgent.xcframework ./mobile
xcrun --sdk iphoneos clang -fsyntax-only -fobjc-arc -fmodules -arch arm64 -miphoneos-version-min=16.0 -isysroot "$sdk" -F dist/VoiceMCPAgent.xcframework/ios-arm64 native/VMATunnelBridge.m
# Ship available upstream license/notice files alongside the binary.
mkdir -p dist/third-party-notices
while IFS='|' read -r module version dir; do
  [[ -n "$version" && -d "$dir" ]] || continue
  out="dist/third-party-notices/$module@$version"
  for file in "$dir"/LICENSE* "$dir"/NOTICE* "$dir"/COPYING*; do
    [[ -f "$file" ]] || continue
    mkdir -p "$out"
    cp "$file" "$out/"
  done
done < <(go list -m -f '{{.Path}}|{{.Version}}|{{.Dir}}' all)
