// Toggles the backlight of external keyboards that wire it to the Scroll Lock LED.
// See README.md. Build and install with ./install.sh
#include <IOKit/IOMessage.h>
#include <IOKit/hid/IOHIDLib.h>
#include <IOKit/hidsystem/IOHIDLib.h> // IOHIDRequestAccess
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <dispatch/dispatch.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define LABEL "local.keyboard-backlight" // also in install.sh and uninstall.sh
#define PREFS_KEY CFSTR("toggleKeyUsage")

static IOHIDManagerRef manager;
static io_connect_t powerPort;
static int lit = 1;
static int choosing = 0; // the next key pressed becomes the toggle key
static int toggleKey = kHIDUsage_KeyboardScrollLock;

static CFDictionaryRef intDict(CFStringRef k1, int v1, CFStringRef k2, int v2) {
    CFNumberRef n1 = CFNumberCreate(NULL, kCFNumberIntType, &v1);
    CFNumberRef n2 = CFNumberCreate(NULL, kCFNumberIntType, &v2);
    const void *keys[] = {k1, k2};
    const void *values[] = {n1, n2};
    CFDictionaryRef dict = CFDictionaryCreate(NULL, keys, values, 2,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFRelease(n1);
    CFRelease(n2);
    return dict;
}

static CFDictionaryRef elementMatch(int page, int usage) {
    return intDict(CFSTR(kIOHIDElementUsagePageKey), page, CFSTR(kIOHIDElementUsageKey), usage);
}

// Keyboards without a Scroll Lock LED, such as the Mac's own, are left alone.
static void applyLightTo(const void *device, void *ctx) {
    IOHIDDeviceRef keyboard = (IOHIDDeviceRef)device;
    CFDictionaryRef match = elementMatch(kHIDPage_LEDs, kHIDUsage_LED_ScrollLock);
    CFArrayRef leds = IOHIDDeviceCopyMatchingElements(keyboard, match, kIOHIDOptionsTypeNone);
    CFRelease(match);
    if (!leds) return;
    if (CFArrayGetCount(leds) > 0) {
        IOHIDElementRef led = (IOHIDElementRef)CFArrayGetValueAtIndex(leds, 0);
        IOHIDValueRef value = IOHIDValueCreateWithIntegerValue(NULL, led, 0, lit);
        IOReturn r = IOHIDDeviceSetValue(keyboard, led, value);
        if (r != kIOReturnSuccess) fprintf(stderr, "set LED failed: 0x%08x\n", r);
        CFRelease(value);
    }
    CFRelease(leds);
}

static void applyLight(void) {
    CFSetRef keyboards = IOHIDManagerCopyDevices(manager);
    if (!keyboards) return;
    CFSetApplyFunction(keyboards, applyLightTo, NULL);
    CFRelease(keyboards);
}

// macOS rewrites the LEDs itself after Caps Lock, plug-in and wake; go after it.
static void applyLightSoon(void) {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 500 * NSEC_PER_MSEC),
                   dispatch_get_main_queue(), ^{ applyLight(); });
}

// Normally only the toggle key and Caps Lock are delivered to this program.
static void updateKeyFilter(void) {
    if (choosing) {
        IOHIDManagerSetInputValueMatching(manager, NULL);
        return;
    }
    CFDictionaryRef toggle = elementMatch(kHIDPage_KeyboardOrKeypad, toggleKey);
    CFDictionaryRef caps = elementMatch(kHIDPage_KeyboardOrKeypad, kHIDUsage_KeyboardCapsLock);
    const void *keys[] = {toggle, caps};
    CFArrayRef filter = CFArrayCreate(NULL, keys, 2, &kCFTypeArrayCallBacks);
    IOHIDManagerSetInputValueMatchingMultiple(manager, filter);
    CFRelease(filter);
    CFRelease(toggle);
    CFRelease(caps);
}

static void saveToggleKey(int key) {
    CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &key);
    CFPreferencesSetAppValue(PREFS_KEY, number, CFSTR(LABEL));
    CFRelease(number);
    if (!CFPreferencesAppSynchronize(CFSTR(LABEL)))
        fprintf(stderr, "could not save the toggle key\n");
}

static void onKey(void *ctx, IOReturn r, void *sender, IOHIDValueRef value) {
    IOHIDElementRef element = IOHIDValueGetElement(value);
    int key = (int)IOHIDElementGetUsage(element);
    if (IOHIDElementGetUsagePage(element) != kHIDPage_KeyboardOrKeypad ||
        key < kHIDUsage_KeyboardA || key > kHIDUsage_KeyboardRightGUI ||
        IOHIDValueGetIntegerValue(value) == 0) return; // not a key, or released

    if (choosing) {
        choosing = 0;
        toggleKey = key;
        saveToggleKey(key);
        printf("toggle key changed\n");
        // Not from inside this callback: it replaces the elements being delivered.
        dispatch_async(dispatch_get_main_queue(), ^{ updateKeyFilter(); });
    } else if (key == toggleKey) {
        lit = !lit;
        applyLight();
    }
    if (key == kHIDUsage_KeyboardCapsLock) applyLightSoon();
}

static void onPlugged(void *ctx, IOReturn r, void *sender, IOHIDDeviceRef device) {
    applyLightSoon();
}

static void onPower(void *ctx, io_service_t service, natural_t message, void *arg) {
    if (message == kIOMessageCanSystemSleep || message == kIOMessageSystemWillSleep)
        IOAllowPowerChange(powerPort, (long)arg);
    else if (message == kIOMessageSystemHasPoweredOn)
        applyLightSoon();
}

static int run(void) {
    setlinebuf(stdout);
    // Asks the user the first time. launchd restarts us until it is granted.
    if (!IOHIDRequestAccess(kIOHIDRequestTypeListenEvent)) {
        fprintf(stderr, "waiting for Input Monitoring permission\n");
        return 1;
    }

    Boolean found;
    CFIndex saved = CFPreferencesGetAppIntegerValue(PREFS_KEY, CFSTR(LABEL), &found);
    if (found) toggleKey = (int)saved;

    manager = IOHIDManagerCreate(NULL, kIOHIDOptionsTypeNone);
    CFDictionaryRef keyboards = intDict(CFSTR(kIOHIDPrimaryUsagePageKey), kHIDPage_GenericDesktop,
                                        CFSTR(kIOHIDPrimaryUsageKey), kHIDUsage_GD_Keyboard);
    IOHIDManagerSetDeviceMatching(manager, keyboards);
    CFRelease(keyboards);
    updateKeyFilter();
    IOHIDManagerRegisterInputValueCallback(manager, onKey, NULL);
    IOHIDManagerRegisterDeviceMatchingCallback(manager, onPlugged, NULL);
    IOHIDManagerScheduleWithRunLoop(manager, CFRunLoopGetMain(), kCFRunLoopDefaultMode);
    // Can fail for one keyboard (e.g. held by another program) while others work.
    IOReturn r = IOHIDManagerOpen(manager, kIOHIDOptionsTypeNone);
    if (r != kIOReturnSuccess) fprintf(stderr, "could not open every keyboard: 0x%08x\n", r);

    // `backlight set` sends this signal.
    signal(SIGUSR1, SIG_IGN);
    dispatch_source_t setSignal =
        dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGUSR1, 0, dispatch_get_main_queue());
    dispatch_source_set_event_handler(setSignal, ^{
        choosing = 1;
        updateKeyFilter();
    });
    dispatch_resume(setSignal);

    IONotificationPortRef port;
    io_object_t notifier;
    powerPort = IORegisterForSystemPower(NULL, &port, onPower, &notifier);
    if (!powerPort) {
        fprintf(stderr, "could not register for wake events\n");
        return 1;
    }
    CFRunLoopAddSource(CFRunLoopGetMain(), IONotificationPortGetRunLoopSource(port),
                       kCFRunLoopDefaultMode);

    printf("running\n");
    CFRunLoopRun();
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "run") == 0) return run();
    if (argc == 2 && strcmp(argv[1], "set") == 0) {
        char command[128];
        snprintf(command, sizeof command,
                 "/bin/launchctl kill SIGUSR1 gui/%d/" LABEL " 2>/dev/null", getuid());
        if (system(command) != 0) {
            fprintf(stderr, "backlight isn't running; see ~/Library/Logs/keyboard-backlight.log\n");
            return 1;
        }
        printf("Now press the key you want to use.\n");
        return 0;
    }
    fprintf(stderr, "usage: %s set    choose the toggle key\n"
                    "       %s run    run in the foreground (normally started at login)\n",
            argv[0], argv[0]);
    return 2;
}
