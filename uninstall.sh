#!/bin/bash
# Removes everything install.sh added, and the saved toggle key.
set -euo pipefail

LABEL=local.keyboard-backlight
launchctl bootout "gui/$(id -u)/$LABEL" 2>/dev/null || true
rm -f "$HOME/Library/LaunchAgents/$LABEL.plist" "$HOME/Library/Logs/keyboard-backlight.log"
rm -f "$HOME/Applications/keyboard-backlight/backlight"
rmdir "$HOME/Applications/keyboard-backlight" 2>/dev/null || true
defaults delete "$LABEL" 2>/dev/null || true
echo "Uninstalled. You can also remove \"backlight\" from"
echo "System Settings > Privacy & Security > Input Monitoring."
