#import <AppKit/NSWorkspace.h>

bool macReduceMotionEnabled() {
    return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
}
