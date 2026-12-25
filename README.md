# mac-keyboard-backlight

Turn your external keyboard's backlight on and off on a Mac.

Many inexpensive USB keyboards wire their backlight to the **Scroll Lock** light. Windows
switches that light when you press Scroll Lock. macOS doesn't, so the keyboard stays dark.
This small program does it instead, and keeps the light on after sleep, unplugging and restarts.

It is one C file that uses only Apple's own frameworks. Nothing else is downloaded.

## Will it work for my keyboard?

Probably, if pressing Scroll Lock on a Windows or Linux computer turns the backlight on and off.
It won't help if the backlight is controlled only by an `Fn` shortcut or the maker's own software.

Tested on macOS 27 (Apple silicon) with an AiTNT keyboard that macOS calls `CASUE USB KB`.
Other keyboards are untested; please open an issue to say how yours went. Needs macOS 10.15 or later.

## Install

Paste this into Terminal:

```sh
git clone https://github.com/fohlarbee/mac-keyboard-backlight.git && cd mac-keyboard-backlight && ./install.sh
```

Then allow **backlight** in *System Settings > Privacy & Security > Input Monitoring* when the page
opens. The keyboard lights up about 10 seconds later, and the program starts by itself at every login.

The Mac needs Apple's free Command Line Tools. If they are missing, macOS or the installer tells you;
run `xcode-select --install`, then try again.

## Use

Press **Scroll Lock** to turn the light on or off. To use another key, run this and then press it:

```sh
~/Applications/keyboard-backlight/backlight set
```

Choose a key you don't type with, because it keeps its normal job too. On some Macs, Scroll Lock
also changes the screen brightness; if yours does, choose another key.

## Privacy

macOS requires Input Monitoring for any program that talks to a keyboard. This one asks macOS for
only two keys: your toggle key, and Caps Lock (macOS resets the light when you press it). While you
are choosing a key it receives every key until you press one. It never records your typing and never
uses the network.

## Update

```sh
git pull && ./install.sh
```

After an update macOS may need the permission again: in Input Monitoring, remove **backlight** with
**-**, then add it back.

## Uninstall

```sh
./uninstall.sh
```

## Troubleshooting

See `~/Library/Logs/keyboard-backlight.log`.

- `waiting for Input Monitoring permission`: turn on **backlight** in Input Monitoring. If it is
  already on, remove it and add it again.
- `running`, but the keyboard is dark: press the toggle key once or twice. If nothing changes, its
  backlight probably isn't wired to Scroll Lock.

## License

MIT
