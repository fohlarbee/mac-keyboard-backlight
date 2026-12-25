#!/bin/bash
# Builds the program, installs it for this user and starts it at every login.
set -euo pipefail
cd "$(dirname "$0")"

LABEL=local.keyboard-backlight
DIR="$HOME/Applications/keyboard-backlight"
PLIST="$HOME/Library/LaunchAgents/$LABEL.plist"
LOG="$HOME/Library/Logs/keyboard-backlight.log"
DOMAIN="gui/$(id -u)"

if ! xcode-select -p >/dev/null 2>&1; then
  echo "Apple's Command Line Tools are needed. Run: xcode-select --install"
  echo "Then run ./install.sh again."
  exit 1
fi

clang -Wall -O2 -o backlight backlight.c -framework IOKit -framework CoreFoundation

# Stop a previous version and wait until it is gone.
launchctl bootout "$DOMAIN/$LABEL" 2>/dev/null || true
for _ in {1..20}; do
  launchctl print "$DOMAIN/$LABEL" >/dev/null 2>&1 || break
  sleep 0.5
done

mkdir -p "$DIR" "$HOME/Library/LaunchAgents" "$HOME/Library/Logs"
rm -f "$DIR/backlight"
cp backlight "$DIR/backlight"
cat > "$PLIST" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>Label</key><string>$LABEL</string>
  <key>ProgramArguments</key><array><string>$DIR/backlight</string><string>run</string></array>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key><true/>
  <key>StandardOutPath</key><string>$LOG</string>
  <key>StandardErrorPath</key><string>$LOG</string>
</dict>
</plist>
PLIST
: > "$LOG"
launchctl bootstrap "$DOMAIN" "$PLIST"

sleep 3
if grep -q '^running' "$LOG"; then
  echo "Installed and running. Press Scroll Lock (or the key you chose) to toggle the light."
else
  open -R "$DIR/backlight"
  open "x-apple.systempreferences:com.apple.preference.security?Privacy_ListenEvent"
  cat <<MSG
Installed. One step left: allow it in Input Monitoring (just opened).

  1. Turn on "backlight". If it is not listed, drag it in from the Finder window.
     If it is already on (you are updating), remove it with "-" and add it again.
  2. Wait about 10 seconds. The keyboard should light up.

If it does not, see: $LOG
MSG
fi
