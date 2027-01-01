#include "host_additions.hpp"
#include "ui_bridge.hpp"
#include "profiled_main_thread.hpp"
#include "presentation_frame.hpp"
#include "profiling.hpp"
#include "native_drawing.hpp"
#include "match_turbo.hpp"
#include "match_speed.hpp"
#include "match_debugging.hpp"
#include "new_screens.hpp"
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <map>
#include <set>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <functional>
#include <atomic>

namespace {
std::atomic<bool> match_turbo{false};
std::atomic<bool> native_speed_enabled{false};
std::atomic<std::uint16_t> selected_match_speed{cm::aot::turbo_match_speed};
std::filesystem::path match_speed_preference;
std::atomic<bool> debugging_available{false};
std::atomic<std::uint32_t> debugging_features{0};
std::filesystem::path debugging_preference;
std::atomic<bool> screens_available{false};
std::atomic<bool> screens_enabled{cm::aot::default_new_screens};
std::filesystem::path screens_preference;
std::atomic<bool> additions_suspended{false};
// Main-thread only. The game accesses the owner solely through on_main.
cm::aot::NativeUI* active_ui = nullptr;
// One Dock tile per application. AppKit callbacks and the NativeUI bridge
// access this counter on the main thread.
NSUInteger pending_holiday_returns = 0;
void dismiss_holiday_badge() {
    if (pending_holiday_returns) {
        pending_holiday_returns = 0;
        NSApp.dockTile.badgeLabel = nil;
    }
}
bool repeated_key_event(NSEvent* event) {
    // isARepeat is undefined for mouse/accessibility menu events and AppKit
    // raises NSInternalInconsistencyException if queried for a non-key event.
    return (event.type == NSEventTypeKeyDown || event.type == NSEventTypeKeyUp) && event.isARepeat;
}
std::uint16_t original_modifiers(NSEventModifierFlags flags) {
    std::uint16_t value = 0;
    if (flags & NSEventModifierFlagCommand) value |= 0x100;
    if (flags & NSEventModifierFlagShift) value |= 0x200;
    if (flags & NSEventModifierFlagCapsLock) value |= 0x400;
    if (flags & NSEventModifierFlagOption) value |= 0x800;
    if (flags & NSEventModifierFlagControl) value |= 0x1000;
    return value;
}
std::uint8_t original_character(NSEvent* event) {
    // AppKit represents navigation keys as Unicode function characters;
    // the original EventRecord uses the MacRoman control-character codes.
    switch (event.keyCode) {
        case 51: return 8; case 117: return 127;
        case 36: return 13; case 76: return 3; case 53: return 27;
        case 48: return 9;
    }
    NSString* text = event.characters;
    if (!text.length) return 0;
    const auto first = [text characterAtIndex:0];
    switch (first) {
        case NSUpArrowFunctionKey: return 30; case NSDownArrowFunctionKey: return 31;
        case NSLeftArrowFunctionKey: return 28; case NSRightArrowFunctionKey: return 29;
        case NSHomeFunctionKey: return 1; case NSEndFunctionKey: return 4;
        case NSPageUpFunctionKey: return 11; case NSPageDownFunctionKey: return 12;
        case NSHelpFunctionKey: return 5;
    }
    if (first >= NSF1FunctionKey && first <= NSF35FunctionKey) return 16;
    NSData* bytes = [[text substringToIndex:1] dataUsingEncoding:NSMacOSRomanStringEncoding allowLossyConversion:NO];
    return bytes.length == 1 ? *static_cast<const std::uint8_t*>(bytes.bytes) : 0;
}
}

// A dialog's content view: Dialog Manager coordinates grow downward.
@interface CMDialogView : NSView
@end
@implementation CMDialogView
- (BOOL)isFlipped { return YES; }
@end
@interface CMDialogPanel : NSPanel {
@public
    cm::aot::UIEventQueue* pending;
}
@end
@implementation CMDialogPanel
- (BOOL)performKeyEquivalent:(NSEvent*)event {
    const auto modifiers = event.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagShift |
                                                  NSEventModifierFlagControl | NSEventModifierFlagOption);
    if (event.type == NSEventTypeKeyDown && event.keyCode == 1 && modifiers == NSEventModifierFlagCommand) {
        if (!event.isARepeat && pending) pending->push_back({cm::aot::UIEvent::Kind::quick_save});
        return YES;
    }
    return [super performKeyEquivalent:event];
}
@end
// Records the clicked item. The Dialog Manager never changes a control's
// value itself, so every check box and radio button gets back the value it
// had (AppKit toggles the one clicked and clears its radio siblings).
@interface CMDialogTarget : NSObject {
@public
    std::int16_t clicked;
    NSMutableArray<NSButton*>* toggles;
    NSMutableArray<NSNumber*>* values;
}
- (void)itemAction:(NSButton*)sender;
@end
@implementation CMDialogTarget
- (void)itemAction:(NSButton*)sender {
    for (NSUInteger n = 0; n < toggles.count; ++n) toggles[n].state = values[n].integerValue;
    clicked = std::int16_t(sender.tag);
}
@end

@interface CMNativeWindow : NSPanel
@property(nonatomic) BOOL acceptsActivation;
@end
@implementation CMNativeWindow
- (BOOL)canBecomeKeyWindow { return self.acceptsActivation; }
- (BOOL)canBecomeMainWindow { return self.acceptsActivation; }
@end

@interface CMNativeView : NSView {
@public
    cm::aot::UIEventQueue* pending;
    std::uint32_t token;
    bool paintQueued;
    double wheelRemainder;
    cm::aot::LegacyRect logicalBounds;
    CGImageRef sourceImage;
    CGImageRef nativeBackground;
    std::shared_ptr<const cm::aot::NativeDrawing> nativeDrawing;
    // Where the canvas is drawn in this view (view points, downward Y) and at what scale: the presentation fit, which
    // drawing and input share. The primary view letterboxes the rest; a related panel's view is its canvas exactly.
    double fitX, fitY, fitScale;
    bool letterbox;
}
- (cm::aot::PresentationPoint)logicalPoint:(NSPoint)local;
- (NSPoint)viewPoint:(cm::aot::PresentationPoint)logical;
@property(nonatomic, strong) NSImage* renderedImage;
@end
@implementation CMNativeView
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent*)event { (void)event; return YES; }
- (cm::aot::PresentationPoint)logicalPoint:(NSPoint)local {
    return {logicalBounds[1] + (local.x - fitX) / fitScale, logicalBounds[0] + (local.y - fitY) / fitScale};
}
- (NSPoint)viewPoint:(cm::aot::PresentationPoint)logical {
    return NSMakePoint(fitX + (logical.x - logicalBounds[1]) * fitScale, fitY + (logical.y - logicalBounds[0]) * fitScale);
}
- (void)queueInput:(NSEvent*)native kind:(cm::aot::UIEvent::Kind)kind {
    if (!pending) return;
    if (kind == cm::aot::UIEvent::Kind::mouse_down || kind == cm::aot::UIEvent::Kind::key_down)
        dismiss_holiday_badge();
    cm::aot::UIEvent event{kind, token};
    // The view's own fit, the inverse of its drawing (continuous polling inverts the same fit in screen
    // coordinates). Positions on the letterbox fall outside the original panel. The menu bar lies above every
    // window, so an event that reached this view is never in it.
    const auto point = [self logicalPoint:[self convertPoint:native.locationInWindow fromView:nil]];
    event.x = std::int16_t(std::clamp(std::floor(point.x), double(INT16_MIN), double(INT16_MAX)));
    event.y = std::int16_t(std::clamp(std::floor(point.y), double(INT16_MIN), double(INT16_MAX)));
    event.modifiers = original_modifiers(native.modifierFlags);
    if (kind != cm::aot::UIEvent::Kind::mouse_down && (NSEvent.pressedMouseButtons & 1) == 0)
        event.modifiers |= 0x80;
    if (self.window.isKeyWindow) event.modifiers |= 1;
    // Match Carbon's EventTimeToTicks rounding, retaining defined 32-bit wrap.
    event.when = std::uint32_t(std::uint64_t(std::floor(native.timestamp * 60 + 0.5)));
    if (kind == cm::aot::UIEvent::Kind::mouse_down || kind == cm::aot::UIEvent::Kind::mouse_up) {
        if (native.type == NSEventTypeLeftMouseDown || native.type == NSEventTypeLeftMouseUp) event.button = 1;
        else if (native.type == NSEventTypeRightMouseDown || native.type == NSEventTypeRightMouseUp) event.button = 2;
        else event.button = std::uint16_t(native.buttonNumber + 1);
    }
    if (kind == cm::aot::UIEvent::Kind::key_down || kind == cm::aot::UIEvent::Kind::key_up || kind == cm::aot::UIEvent::Kind::auto_key)
        event.message = (std::uint32_t(native.keyCode) << 8) | original_character(native);
    if (kind == cm::aot::UIEvent::Kind::wheel) {
        // deltaY is AppKit's line delta even for a precise trackpad. Retain
        // fractions between events instead of dropping small wheel movements.
        wheelRemainder += native.deltaY;
        event.wheel_delta = std::int32_t(std::trunc(wheelRemainder));
        wheelRemainder -= event.wheel_delta;
        if (!event.wheel_delta) return;
    }
    if (kind == cm::aot::UIEvent::Kind::mouse_moved) event.message = 0xfa000000;
    pending->push_back(std::move(event));
}
- (void)mouseDown:(NSEvent*)event { [self queueInput:event kind:cm::aot::UIEvent::Kind::mouse_down]; }
- (void)mouseUp:(NSEvent*)event { [self queueInput:event kind:cm::aot::UIEvent::Kind::mouse_up]; }
- (void)rightMouseDown:(NSEvent*)event { [self mouseDown:event]; }
- (void)rightMouseUp:(NSEvent*)event { [self mouseUp:event]; }
- (void)otherMouseDown:(NSEvent*)event { [self mouseDown:event]; }
- (void)otherMouseUp:(NSEvent*)event { [self mouseUp:event]; }
- (void)mouseMoved:(NSEvent*)event {
    [self queueInput:event kind:cm::aot::UIEvent::Kind::mouse_moved];
}
- (void)mouseDragged:(NSEvent*)event { [self mouseMoved:event]; }
- (void)rightMouseDragged:(NSEvent*)event { [self mouseMoved:event]; }
- (void)otherMouseDragged:(NSEvent*)event { [self mouseMoved:event]; }
- (void)dealloc {
    if (sourceImage) CGImageRelease(sourceImage);
    if (nativeBackground) CGImageRelease(nativeBackground);
}
- (void)keyDown:(NSEvent*)event {
    // AppKit handles enabled command shortcuts first. Swallow disabled/repeated
    // command equivalents here instead of leaking them into bitmap text fields
    // or the original Command-S sound toggle.
    if ((event.modifierFlags & NSEventModifierFlagCommand) &&
        (event.keyCode == 1 || event.keyCode == 31 || event.keyCode == 36 || event.keyCode == 43 || event.keyCode == 33)) {
        NSBeep(); return;
    }
    [self queueInput:event kind:event.isARepeat ? cm::aot::UIEvent::Kind::auto_key : cm::aot::UIEvent::Kind::key_down];
}
- (void)keyUp:(NSEvent*)event { [self queueInput:event kind:cm::aot::UIEvent::Kind::key_up]; }
- (void)scrollWheel:(NSEvent*)event { [self queueInput:event kind:cm::aot::UIEvent::Kind::wheel]; }
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    CGContextRef context = NSGraphicsContext.currentContext.CGContext;
    if (letterbox) {
        CGContextSetRGBFillColor(context, .11, .11, .12, 1);
        CGContextFillRect(context, NSRectToCGRect(self.bounds));
    }
    if (self.renderedImage) {
        // Draw original pixels directly into AppKit's backing context, at the
        // fit: the image's own size times the fit scale, from the fit origin.
        CGImageRef image = nativeBackground ? nativeBackground : sourceImage;
        const auto target = CGRectMake(fitX, fitY, CGImageGetWidth(image) * fitScale, CGImageGetHeight(image) * fitScale);
        // Whole device pixels per canvas pixel (1:1 on Retina is 2): nearest
        // neighbour keeps it sharp. A fractional ratio (a legacy screen scaled
        // up) would give pixel columns of uneven width, so 1-pixel lines and
        // glyph stems alternate in weight; filter it instead. Vector text and
        // shapes are drawn afterwards and stay crisp either way.
        const auto device = fitScale * self.window.backingScaleFactor;
        CGContextSaveGState(context);
        CGContextSetInterpolationQuality(context, std::abs(device - std::round(device)) < 1e-6
            ? kCGInterpolationNone : kCGInterpolationMedium);
        CGContextSetBlendMode(context, kCGBlendModeCopy);
        CGContextTranslateCTM(context, 0, self.bounds.size.height);
        CGContextScaleCTM(context, 1, -1);
        CGContextDrawImage(context, CGRectMake(target.origin.x, self.bounds.size.height - CGRectGetMaxY(target),
                                               target.size.width, target.size.height), image);
        CGContextRestoreGState(context);
        if (nativeDrawing) {
            CGContextSaveGState(context);
            CGContextClipToRect(context, target);
            CGContextTranslateCTM(context, target.origin.x, target.origin.y);
            CGContextScaleCTM(context, target.size.width / nativeDrawing->width,
                             target.size.height / nativeDrawing->height);
            cm::aot::draw_native_shapes(context, *nativeDrawing);
            CGContextRestoreGState(context);
        }
    } else if (pending && !paintQueued) {
        paintQueued = true;
        pending->push_back({cm::aot::UIEvent::Kind::update, token});
    }
}
@end

// The squad shortcuts' transient message: a rounded dark label over the game view. It never takes the mouse.
@interface CMToastView : NSView
@property(nonatomic, copy) NSString* text;
@property(nonatomic) CGFloat fontSize;
@end
@implementation CMToastView
- (NSView*)hitTest:(NSPoint)point { (void)point; return nil; }
- (BOOL)isFlipped { return YES; }
- (BOOL)isAccessibilityElement { return YES; }
- (NSAccessibilityRole)accessibilityRole { return NSAccessibilityStaticTextRole; }
- (id)accessibilityValue { return self.text; }
- (NSDictionary*)textAttributes {
    return @{NSFontAttributeName: [NSFont boldSystemFontOfSize:self.fontSize], NSForegroundColorAttributeName: NSColor.whiteColor};
}
- (NSSize)textSize { return [self.text sizeWithAttributes:self.textAttributes]; }
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const auto bounds = self.bounds;
    NSBezierPath* shape = [NSBezierPath bezierPathWithRoundedRect:bounds xRadius:bounds.size.height / 4 yRadius:bounds.size.height / 4];
    [[NSColor colorWithCalibratedWhite:0.08 alpha:0.9] setFill];
    [shape fill];
    const auto size = self.textSize;
    [self.text drawAtPoint:NSMakePoint((bounds.size.width - size.width) / 2, (bounds.size.height - size.height) / 2)
        withAttributes:self.textAttributes];
}
@end
@interface CMNativeAppDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate> {
@public
    cm::aot::UIEventQueue* pending;
    std::set<std::filesystem::path>* hostArguments;
    std::map<std::uint32_t, CMNativeWindow*>* gameWindows;
    bool launching;
    bool launchedWithDocuments; // the open-documents event stands for the launch's
    std::function<void()> refreshPresentation;
    std::function<void(NSWindow*)> movePresentation;
    std::function<void(NSWindow*)> resizePresentation;
    // A full-screen transition of a window: starting (false) or settled, entered, exited or failed (true).
    std::function<void(NSWindow*, bool)> fullScreenPresentation;
    std::function<void(cm::aot::DirectCommand)> selectCommand;
    std::function<void()> selectQuickSave;
}
- (void)originalMenuAction:(NSMenuItem*)sender;
- (void)directCommandAction:(NSMenuItem*)sender;
- (void)quickSaveAction:(NSMenuItem*)sender;
- (void)originalQuitAction:(NSMenuItem*)sender;
- (void)validationClick:(NSMenuItem*)sender;
- (void)validationMove:(NSMenuItem*)sender;
@end
@implementation CMNativeAppDelegate
- (void)directCommandAction:(NSMenuItem*)sender {
    if (sender.enabled && !repeated_key_event(NSApp.currentEvent)) selectCommand(cm::aot::DirectCommand(sender.tag));
}
- (void)quickSaveAction:(NSMenuItem*)sender {
    if (sender.enabled && !repeated_key_event(NSApp.currentEvent)) selectQuickSave();
}
- (void)applicationDidChangeScreenParameters:(NSNotification*)notification {
    (void)notification; if (refreshPresentation) refreshPresentation();
}
- (void)windowDidChangeScreen:(NSNotification*)notification {
    if (movePresentation) movePresentation(notification.object);
    if (refreshPresentation) refreshPresentation();
}
- (void)windowDidChangeBackingProperties:(NSNotification*)notification {
    (void)notification; if (refreshPresentation) refreshPresentation();
}
- (void)windowDidMove:(NSNotification*)notification {
    if (movePresentation) movePresentation(notification.object);
}
- (void)windowDidResize:(NSNotification*)notification {
    if (resizePresentation) resizePresentation(notification.object);
}
- (void)windowDidEndLiveResize:(NSNotification*)notification {
    if (resizePresentation) resizePresentation(notification.object);
}
- (void)windowWillEnterFullScreen:(NSNotification*)notification {
    if (fullScreenPresentation) fullScreenPresentation(notification.object, false);
}
- (void)windowDidEnterFullScreen:(NSNotification*)notification {
    if (fullScreenPresentation) fullScreenPresentation(notification.object, true);
}
- (void)windowWillExitFullScreen:(NSNotification*)notification {
    if (fullScreenPresentation) fullScreenPresentation(notification.object, false);
}
- (void)windowDidExitFullScreen:(NSNotification*)notification {
    if (fullScreenPresentation) fullScreenPresentation(notification.object, true);
}
- (void)windowDidFailToEnterFullScreen:(NSWindow*)window {
    if (fullScreenPresentation) fullScreenPresentation(window, true);
}
- (void)windowDidFailToExitFullScreen:(NSWindow*)window {
    if (fullScreenPresentation) fullScreenPresentation(window, true);
}
- (BOOL)windowShouldClose:(NSWindow*)window {
    if (!(window.styleMask & NSWindowStyleMaskTitled)) return YES;
    if (!pending->contains(cm::aot::UIEvent::Kind::quit)) pending->push_back({cm::aot::UIEvent::Kind::quit});
    // Keep the window alive while the original game asks about saving/exiting.
    return NO;
}
- (void)validationPosition:(BOOL)click {
    // A native accessibility action remains usable when a UI driver's pixel
    // click mapping is lost after a long main-thread simulation. This explicit
    // test-device dialog still delivers ordinary input to the original engine.
    CMNativeWindow* target = nil;
    for (NSWindow* candidate in NSApp.orderedWindows) {
        if ([candidate isKindOfClass:CMNativeWindow.class] &&
            ((CMNativeWindow*)candidate).acceptsActivation) {
            target = (CMNativeWindow*)candidate;
            break;
        }
    }
    if (!target) {
        for (const auto& [token, candidate] : *gameWindows) {
            (void)token;
            if (!candidate.acceptsActivation) continue;
            if (target) { NSBeep(); return; } // Do not guess between hidden game windows.
            target = candidate;
        }
    }
    if (!target) { NSBeep(); return; }
    NSAlert* dialog = [NSAlert new];
    dialog.messageText = click ? @"Validation click" : @"Validation move";
    dialog.informativeText = click
        ? @"Enter a position in the game image, measured from its top-left corner. This sends one unmodified left click to the original game."
        : @"Enter a position in the game image, measured from its top-left corner. This sends one mouse movement to the original game.";
    [dialog addButtonWithTitle:click ? @"Send click" : @"Send move"];
    [dialog addButtonWithTitle:@"Cancel"];
    NSView* fields = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 260, 64)];
    NSTextField* x = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 34, 260, 24)];
    NSTextField* y = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 260, 24)];
    x.placeholderString = @"X coordinate"; x.accessibilityLabel = @"X coordinate";
    y.placeholderString = @"Y coordinate"; y.accessibilityLabel = @"Y coordinate";
    [fields addSubview:x]; [fields addSubview:y];
    dialog.accessoryView = fields;
    dialog.window.initialFirstResponder = x;
    if ([dialog runModal] != NSAlertFirstButtonReturn) return;
    NSInteger horizontal = 0, vertical = 0;
    NSScanner* sx = [NSScanner scannerWithString:x.stringValue];
    NSScanner* sy = [NSScanner scannerWithString:y.stringValue];
    CMNativeView* view = (CMNativeView*)target.contentView;
    if (![sx scanInteger:&horizontal] || !sx.atEnd || ![sy scanInteger:&vertical] || !sy.atEnd ||
        horizontal < 0 || vertical < 0 || horizontal >= view->logicalBounds[3] - view->logicalBounds[1] || vertical >= view->logicalBounds[2] - view->logicalBounds[0]) {
        NSBeep(); return;
    }
    const auto point = [view convertPoint:[view viewPoint:{view->logicalBounds[1] + horizontal + .5,
                                                           view->logicalBounds[0] + vertical + .5}] toView:nil];
    const auto timestamp = NSProcessInfo.processInfo.systemUptime;
    if (!click) {
        NSEvent* event = [NSEvent mouseEventWithType:NSEventTypeMouseMoved
            location:point modifierFlags:0 timestamp:timestamp
            windowNumber:target.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0];
        [view mouseMoved:event];
        return;
    }
    for (unsigned released = 0; released < 2; ++released) {
        NSEvent* event = [NSEvent mouseEventWithType:released ? NSEventTypeLeftMouseUp : NSEventTypeLeftMouseDown
            location:point modifierFlags:0 timestamp:timestamp + released * 0.08
            windowNumber:target.windowNumber context:nil eventNumber:0 clickCount:1 pressure:released ? 0 : 1];
        [view queueInput:event kind:released ? cm::aot::UIEvent::Kind::mouse_up : cm::aot::UIEvent::Kind::mouse_down];
    }
}
- (void)validationClick:(NSMenuItem*)sender { (void)sender; [self validationPosition:YES]; }
- (void)validationMove:(NSMenuItem*)sender { (void)sender; [self validationPosition:NO]; }
- (void)originalMenuAction:(NSMenuItem*)sender {
    if (!sender.enabled || repeated_key_event(NSApp.currentEvent)) return;
    if (sender.tag == 0x00020001 && selectCommand) { selectCommand(cm::aot::DirectCommand::save_game); return; }
    if (pending->contains(cm::aot::UIEvent::Kind::menu)) { NSBeep(); return; }
    cm::aot::UIEvent event{cm::aot::UIEvent::Kind::menu};
    event.message = std::uint32_t(sender.tag);
    pending->push_back(std::move(event));
}
- (void)originalQuitAction:(NSMenuItem*)sender {
    (void)sender;
    pending->push_back({cm::aot::UIEvent::Kind::quit});
}
- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    (void)notification;
    launching = false;
    // As on the original system, a launch with documents sends 'odoc' alone.
    if (!launchedWithDocuments) pending->push_back({cm::aot::UIEvent::Kind::launch});
}
- (void)applicationDidBecomeActive:(NSNotification*)notification {
    (void)notification;
    dismiss_holiday_badge();
    cm::aot::UIEvent event{cm::aot::UIEvent::Kind::suspend_resume};
    event.message = 0x01000001;
    pending->push_back(event);
}
- (void)applicationDidResignActive:(NSNotification*)notification {
    (void)notification;
    cm::aot::UIEvent event{cm::aot::UIEvent::Kind::suspend_resume};
    event.message = 0x01000000;
    pending->push_back(event);
}
- (void)windowDidBecomeKey:(NSNotification*)notification {
    NSWindow* window = notification.object;
    CMNativeView* view = (CMNativeView*)window.contentView;
    cm::aot::UIEvent event{cm::aot::UIEvent::Kind::activate, view->token};
    event.modifiers = 1;
    pending->push_back(event);
}
- (void)windowDidResignKey:(NSNotification*)notification {
    NSWindow* window = notification.object;
    CMNativeView* view = (CMNativeView*)window.contentView;
    pending->push_back({cm::aot::UIEvent::Kind::activate, view->token});
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)application {
    (void)application;
    pending->push_back({cm::aot::UIEvent::Kind::quit});
    // Let the original game perform its save/quit checks before it exits.
    return NSTerminateCancel;
}
// The Finder's Print: a print-documents event the original answers itself.
- (NSApplicationPrintReply)application:(NSApplication*)application printFiles:(NSArray<NSString*>*)files
                          withSettings:(NSDictionary<NSPrintInfoAttributeKey, id>*)settings
                       showPrintPanels:(BOOL)showPrintPanels {
    (void)application; (void)settings; (void)showPrintPanels;
    cm::aot::UIEvent event{cm::aot::UIEvent::Kind::print_files};
    for (NSString* path in files) {
        const auto file = std::filesystem::absolute(path.fileSystemRepresentation).lexically_normal();
        if (!launching || !hostArguments->contains(file)) event.files.push_back(file);  // as openFiles
    }
    if (!event.files.empty()) pending->push_back(std::move(event));
    // The original's handler declines the event (errAEEventNotHandled):
    // nothing is printed.
    return NSPrintingFailure;
}
- (void)application:(NSApplication*)application openFiles:(NSArray<NSString*>*)files {
    cm::aot::UIEvent event{cm::aot::UIEvent::Kind::open_files};
    for (NSString* path in files) {
        const auto file = std::filesystem::absolute(path.fileSystemRepresentation).lexically_normal();
        // The native host consumes its CLI arguments as segment/game paths.
        // AppKit also reports those arguments as documents during launch.
        // Preserve genuine Finder requests and all later open-file events.
        if (!launching || !hostArguments->contains(file)) event.files.push_back(file);
    }
    if (!event.files.empty()) {
        if (launching) launchedWithDocuments = true;
        pending->push_back(std::move(event));
    }
    [application replyToOpenOrPrint:NSApplicationDelegateReplySuccess];
}
@end

namespace cm::aot {
namespace {
struct StartupEvents {
    UIEventQueue pending;
    std::set<std::filesystem::path> arguments;
    std::map<std::uint32_t, CMNativeWindow*> windows;
    CMNativeAppDelegate* delegate = [CMNativeAppDelegate new];
    StartupEvents() {
        delegate->pending = &pending;
        delegate->hostArguments = &arguments;
        delegate->gameWindows = &windows;
        delegate->launching = true;
        delegate->launchedWithDocuments = false;
        NSArray<NSString*>* values = NSProcessInfo.processInfo.arguments;
        for (NSUInteger i = 1; i < values.count; ++i)
            arguments.insert(std::filesystem::absolute(values[i].fileSystemRepresentation).lexically_normal());
        [NSApp setDelegate:delegate];
    }
    ~StartupEvents() { if (NSApp.delegate == delegate) [NSApp setDelegate:nil]; }
};
std::unique_ptr<StartupEvents> startup_events; // main-thread only
}
void prepare_native_ui() {
    if (!on_main_thread()) throw std::logic_error("UI bootstrap must run on main");
    [NSApplication sharedApplication];
    if (!active_ui && !startup_events) startup_events = std::make_unique<StartupEvents>();
}
void suspend_host_additions(bool suspended) { additions_suspended.store(suspended, std::memory_order_relaxed); }
bool host_additions_suspended() { return additions_suspended.load(std::memory_order_relaxed); }
bool new_screens_available() { return screens_available && !host_additions_suspended(); }
bool new_screens_enabled() { return new_screens_available() && screens_enabled; }
void initialize_new_screens(const std::filesystem::path& preference) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("initialize_new_screens", [&] { initialize_new_screens(preference); });
    screens_available = true;
    screens_enabled = default_new_screens;
    screens_preference = preference;
    if (preference.empty()) return;
    @autoreleasepool {
        std::error_code error;
        const auto size = std::filesystem::file_size(preference, error);
        if (error || size > 4096) return;
        NSData* data = [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:preference.c_str()]];
        id value = data ? [NSPropertyListSerialization propertyListWithData:data
            options:NSPropertyListImmutable format:nullptr error:nil] : nil;
        if ([value isKindOfClass:NSDictionary.class] && [value[@"Version"] isEqual:@1] &&
            [value[@"NewScreens"] isKindOfClass:NSNumber.class] &&
            ([value[@"NewScreens"] isEqual:@YES] || [value[@"NewScreens"] isEqual:@NO]))
            screens_enabled = [value[@"NewScreens"] boolValue];
    }
}
void select_new_screens(bool enabled) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("select_new_screens", [&] { select_new_screens(enabled); });
    if (!screens_available || enabled == screens_enabled) return;
    if (!screens_preference.empty()) {
        @autoreleasepool {
            NSData* data = [NSPropertyListSerialization dataWithPropertyList:@{@"Version": @1, @"NewScreens": @(enabled)}
                format:NSPropertyListXMLFormat_v1_0 options:0 error:nil];
            std::error_code error;
            std::filesystem::create_directories(screens_preference.parent_path(), error);
            if (error || !data || ![data writeToFile:[NSString stringWithUTF8String:screens_preference.c_str()]
                options:NSDataWritingAtomic error:nil]) throw std::runtime_error("Cannot save New Screens preference");
        }
    }
    screens_enabled = enabled;
}
bool match_turbo_enabled() { return match_turbo; }
void set_match_turbo_enabled(bool enabled) { match_turbo = enabled; }
bool native_match_speed_enabled() { return native_speed_enabled && !host_additions_suspended(); }
bool native_debugging_available() { return debugging_available && !host_additions_suspended(); }
bool native_debugging_enabled() { return native_debugging_features() != 0; }
std::uint32_t native_debugging_features() { return native_debugging_available() ? debugging_features.load() : 0; }
bool native_debugging_feature(DebugFeature feature) {
    return unsigned(feature) < debug_feature_count && (native_debugging_features() & (1u << unsigned(feature)));
}
void initialize_native_debugging(bool enabled) { debugging_available = true; debugging_features = enabled ? all_debug_features : 0; }
void select_native_debugging(bool enabled) { select_native_debugging_features(enabled ? all_debug_features : 0); }
void select_native_debugging_features(std::uint32_t features) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("select_native_debugging_features", [&] { select_native_debugging_features(features); });
    features &= all_debug_features;
    if (!debugging_available || features == debugging_features) return;
    if (!debugging_preference.empty()) {
        @autoreleasepool {
            NSData* data = [NSPropertyListSerialization dataWithPropertyList:@{@"Version": @2, @"Features": @(features)}
                format:NSPropertyListXMLFormat_v1_0 options:0 error:nil];
            std::error_code error;
            std::filesystem::create_directories(debugging_preference.parent_path(), error);
            if (error || !data || ![data writeToFile:[NSString stringWithUTF8String:debugging_preference.c_str()]
                options:NSDataWritingAtomic error:nil]) throw std::runtime_error("Cannot save Debugging preference");
        }
    }
    debugging_features = features;
}
std::uint16_t native_match_speed() { return selected_match_speed; }
void initialize_native_match_speed(std::uint16_t value) {
    native_speed_enabled = true;
    selected_match_speed = valid_match_speed(value) ? value : turbo_match_speed;
    match_turbo = true;
}
void select_native_match_speed(std::uint16_t value) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("select_native_match_speed", [&] { select_native_match_speed(value); });
    if (!native_speed_enabled || !valid_match_speed(value) || value == selected_match_speed) return;
    selected_match_speed = value;
    if (match_speed_preference.empty()) return;
    @autoreleasepool {
        NSDictionary* preference = @{@"Version": @1, @"MatchSpeed": @(value)};
        NSData* data = [NSPropertyListSerialization dataWithPropertyList:preference
            format:NSPropertyListXMLFormat_v1_0 options:0 error:nil];
        std::error_code error;
        std::filesystem::create_directories(match_speed_preference.parent_path(), error);
        if (error || !data || ![data writeToFile:[NSString stringWithUTF8String:match_speed_preference.c_str()]
                options:NSDataWritingAtomic error:nil])
            std::fprintf(stderr, "Match speed preference could not be saved; the current choice remains usable.\n");
    }
}
std::uint16_t legacy_event_mask(const UIEvent& event) {
    switch (event.kind) {
        case UIEvent::Kind::launch: case UIEvent::Kind::quit: case UIEvent::Kind::open_files: case UIEvent::Kind::print_files: case UIEvent::Kind::quick_save: return 0x0400;
        case UIEvent::Kind::mouse_down: case UIEvent::Kind::menu: case UIEvent::Kind::command: return 2;
        case UIEvent::Kind::mouse_up: return 4;
        case UIEvent::Kind::key_down: return 8;
        case UIEvent::Kind::key_up: return 16;
        case UIEvent::Kind::auto_key: return 32;
        case UIEvent::Kind::update: return 64;
        case UIEvent::Kind::activate: return 256;
        case UIEvent::Kind::suspend_resume: case UIEvent::Kind::mouse_moved: return 0x8000;
        case UIEvent::Kind::wheel: return 0; // Delivered through the Carbon handler, not EventRecord.
    }
}
namespace {
std::uint16_t native_event_mask(NSEvent* event) {
    switch (event.type) {
        case NSEventTypeLeftMouseDown: case NSEventTypeRightMouseDown: case NSEventTypeOtherMouseDown: return 2;
        case NSEventTypeLeftMouseUp: case NSEventTypeRightMouseUp: case NSEventTypeOtherMouseUp: return 4;
        case NSEventTypeKeyDown: return event.isARepeat ? 32 : 8;
        case NSEventTypeKeyUp: return 16;
        case NSEventTypeMouseMoved: return 0x8000;
        default: return 0;
    }
}
NSString* menu_text(const std::string& bytes) {
    NSString* value = [[NSString alloc] initWithBytes:bytes.data() length:bytes.size() encoding:NSMacOSRomanStringEncoding];
    if (!value) throw std::runtime_error("Invalid original menu text");
    return value;
}
constexpr std::uint32_t quit_command = 0x71756974;
}
std::vector<LegacyRect> NativeUI::desktop_rectangles() {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("desktop_rectangles", [&] { return desktop_rectangles(); });
    @autoreleasepool {
        // AppKit supplies the current usable desktop, accounting for menu bars
        // and the Dock. Convert Cocoa's upward Y axis to original global space.
        const auto height = CGRectGetHeight(CGDisplayBounds(CGMainDisplayID()));
        std::vector<LegacyRect> result;
        for (NSScreen* screen in NSScreen.screens) {
            const auto area = screen.visibleFrame;
            const std::array<double, 4> values{height - NSMaxY(area), NSMinX(area), height - NSMinY(area), NSMaxX(area)};
            LegacyRect rectangle;
            for (unsigned i = 0; i < 4; ++i) {
                if (values[i] < INT16_MIN || values[i] >= INT16_MAX)
                    throw std::runtime_error("Native desktop exceeds original region coordinate limits");
                rectangle[i] = std::int16_t(std::lround(values[i]));
            }
            result.push_back(rectangle);
        }
        if (result.empty()) throw std::runtime_error("Native desktop has no connected screens");
        return result;
    }
}
struct NativeUI::Impl {
    UIEventQueue pending;
    std::set<unsigned short> host_command_keyups;
    std::set<std::filesystem::path> host_arguments;
    CMNativeAppDelegate* delegate;
    std::atomic<bool> finished_launch{false};
    std::atomic<bool> pointer_invalidated{false};
    // Only the isolated validation app opts in. Some UI drivers deliver an
    // AppKit event without moving the physical desktop pointer. Use that event's
    // position for subsequent legacy GetMouse queries in this test mode.
    bool event_pointer = [] {
        const auto value = std::getenv("CM_AOT_VALIDATION_EVENT_POINTER");
        return value && std::strcmp(value, "1") == 0;
    }();
    std::optional<NativePointerState> delivered_pointer;
    std::chrono::steady_clock::time_point validation_release_after{};
    // A working game polls events and the pointer thousands of times a
    // second. Each AppKit pump and pointer read is a window-server round trip,
    // costlier than the game's own work between polls; see poll/pointer_state.
    std::optional<NativePointerState> pointer_reading;
    std::chrono::steady_clock::time_point pointer_read_at{}, pumped_at{};
    // The game edited its own menus: refresh the command items even when the
    // command context is unchanged (refresh_commands re-asserts File > Save).
    bool menus_edited = true;
    std::atomic<std::uint64_t> command_revision{0};
    // Worker mode: whether the game is waiting for input, and when it last
    // stopped waiting (systemUptime). A shortcut is refused while the game has
    // been computing for over a second; the event's age cannot tell any more,
    // since main dequeues continuously.
    std::atomic<bool> worker_waiting{false};
    std::atomic<double> worker_resumed_at{0};
    bool worker_busy() const {
        return game_thread_active() && !event_pointer && !worker_waiting.load() &&
            NSProcessInfo.processInfo.systemUptime - worker_resumed_at.load() > 1.0;
    }
    // The session service_native_ui is running right now. A worker request
    // drained inside that call must neither end it (AppKit is still using it)
    // nor run it again; ends wait in ended_while_serviced until it returns.
    NSModalSession serviced_session = nil;
    std::vector<NSModalSession> ended_while_serviced;
    void end_session(NSModalSession session) {
        if (session == serviced_session) ended_while_serviced.push_back(session);
        else [NSApp endModalSession:session];
    }
    struct Menu { NSMenu* native; std::int16_t id; bool enabled; };
    std::map<std::uint32_t, Menu> menus;
    std::map<std::uint32_t, CMNativeWindow*> windows;
    struct Dialog {
        NSPanel* panel;
        CMDialogTarget* target;
        std::vector<DialogItem> items;
        NSModalSession session = nil;
    };
    std::map<std::uint32_t, Dialog> dialogs;
    std::vector<std::uint32_t> modal_order;
    std::map<std::uint32_t, LegacyRect> logical_bounds;
    struct Geometry {
        std::map<std::uint32_t, LegacyRect> bounds;
        GuiCanvas canvas;
        std::uint32_t primary = 0;
        bool adaptive = false;
    };
    // AppKit alone writes geometry. Readers retain one immutable publication;
    // neither a mutable host container nor an NSWindow crosses this boundary.
    mutable std::mutex geometry_mutex;
    std::shared_ptr<const Geometry> geometry = std::make_shared<const Geometry>();
    std::shared_ptr<const Geometry> geometry_snapshot() const {
        std::lock_guard lock(geometry_mutex);
        return geometry;
    }
    bool publishing_geometry = false;
    std::uint32_t primary_window = 0;
    bool adaptive = false;
    std::optional<PresentationLayout> layout;
    NSMenuItem* full_screen_item = nil;
    std::filesystem::path preference;
    NSMenu* direct_menu = nil;
    CommandContext command_context;
    bool quick_save_available = false;
    std::string command_status = "Unavailable while starting";
    // The squad shortcuts' message. The anchor (the God Mode button's rectangle in canvas coordinates) outlives
    // command_context, which a queued command empties until the game's next boundary.
    CMToastView* toast = nil;
    NSTimeInterval toast_expires = 0;
    std::optional<std::array<std::int32_t, 4>> toast_anchor;
    void place_toast() {
        if (!toast || !toast_anchor || !primary_window || !windows.contains(primary_window)) return;
        auto view = (CMNativeView*)windows.at(primary_window).contentView;
        if (toast.superview != view) [view addSubview:toast];
        const auto& a = *toast_anchor;
        // The rectangle is in the game window's own coordinates; the view maps the canvas's logical (screen) ones.
        const double left = view->logicalBounds[1], top = view->logicalBounds[0];
        const NSPoint top_left = [view viewPoint:{left + a[0], top + a[1]}];
        const NSPoint bottom_right = [view viewPoint:{left + a[2], top + a[3]}];
        const CGFloat height = bottom_right.y - top_left.y;
        const CGFloat scale = height / std::max(1, a[3] - a[1]);
        toast.fontSize = std::max<CGFloat>(11, height * 0.58);
        const CGFloat width = toast.textSize.width + height * 0.9;
        // Right-aligned just left of the button; kept inside the view on a narrow canvas.
        const CGFloat x = std::max<CGFloat>(4, top_left.x - 6 * scale - width);
        toast.frame = NSMakeRect(x, top_left.y, width, height);
        toast.needsDisplay = YES;
    }
    void remove_toast() {
        [toast removeFromSuperview];
        toast = nil;
    }
    void expire_toast() {
        if (toast && NSProcessInfo.processInfo.systemUptime >= toast_expires) remove_toast();
    }
    void refresh_commands() {
        // Leaving the squad (a ready context without its God Mode button) ends the message with it.
        if (command_context.ready) {
            toast_anchor = command_context.god_mode_rect;
            if (!toast_anchor) remove_toast(); else place_toast();
        }
        for (NSMenuItem* item in direct_menu.itemArray) {
            // Squad shortcuts: shown (and given their key) only on the squad that has the drop-down item.
            // AppKit can consume a disabled menu's key equivalent, so outside the squad the key is removed:
            // editors keep Command-A/Select All, and Command-H/E fall through as before.
            const auto command = DirectCommand(item.tag);
            const std::string* title = item.tag == NSInteger(DirectCommand::best_xi) ? &command_context.best_xi_title :
                item.tag == NSInteger(DirectCommand::recover_players) ? &command_context.recover_players_title :
                item.tag == NSInteger(DirectCommand::extend_contracts) ? &command_context.extend_contracts_title : nullptr;
            if (title) {
                item.hidden = title->empty();
                item.keyEquivalent = command_context.ready && command_context.actions[std::size_t(command)] ?
                    (command == DirectCommand::best_xi ? @"a" : command == DirectCommand::recover_players ? @"h" : @"e") : @"";
                if (!item.hidden) item.title = [[NSString alloc] initWithBytes:title->data()
                    length:title->size() encoding:NSISOLatin1StringEncoding];
            }
            if (item.tag >= 0 && item.tag < NSInteger(direct_command_count))
                item.enabled = command_context.ready && command_context.actions[item.tag] != 0;
            else if (item.tag == 101) { item.enabled = NO; }
            else if (item.tag == 102) { item.enabled = quick_save_available; }
            else if (item.tag == 100) { item.title = [NSString stringWithUTF8String:command_status.c_str()]; item.enabled = NO; }
        }
        for (const auto& [token, menu] : menus) {
            (void)token;
            if (menu.id == 2 && menu.native.numberOfItems > 0) {
                NSMenuItem* save = [menu.native itemAtIndex:0];
                save.identifier = @"save_game";
                save.enabled = command_context.ready && command_context.actions[std::size_t(DirectCommand::save_game)] != 0;
            }
        }
    }
    bool applying_layout = false;
    std::map<std::uint32_t, NSCursor*> cursors;
    std::map<std::uint32_t, EventRef> events;
    std::vector<std::uint32_t> menu_bar;
    // Commands and original menu selection numbers are distinct values.
    std::map<std::pair<std::uint32_t, std::uint16_t>, std::uint32_t> commands;
    void append(std::uint32_t token, const MenuItem& item) {
        auto& menu = menus.at(token);
        const auto index = std::uint16_t(menu.native.numberOfItems + 1);
        NSMenuItem* native;
        if (item.text == "-") native = [NSMenuItem separatorItem];
        else {
            if (item.key == 0x1b) throw std::runtime_error("Hierarchical menu resources require a submenu bridge");
            NSString* key = item.key && !(menu.id == 2 && index == 1) ? [menu_text(std::string(1, char(item.key))) lowercaseString] : @"";
            native = [[NSMenuItem alloc] initWithTitle:menu_text(item.text)
                action:@selector(originalMenuAction:) keyEquivalent:key];
            native.target = delegate;
            native.enabled = item.enabled;
            native.state = item.mark ? NSControlStateValueOn : NSControlStateValueOff;
            native.tag = (std::uint32_t(std::uint16_t(menu.id)) << 16) | index;
            if (item.key == 'Q' || item.key == 'q') commands[{token, index}] = quit_command;
            if (item.style) {
                NSFontTraitMask traits = 0;
                if (item.style & 1) traits |= NSBoldFontMask;
                if (item.style & 2) traits |= NSItalicFontMask;
                NSFont* font = [[NSFontManager sharedFontManager] convertFont:[NSFont menuFontOfSize:0] toHaveTrait:traits];
                NSMutableDictionary* attributes = [@{NSFontAttributeName:font} mutableCopy];
                if (item.style & 4) attributes[NSUnderlineStyleAttributeName] = @(NSUnderlineStyleSingle);
                native.attributedTitle = [[NSAttributedString alloc] initWithString:native.title attributes:attributes];
            }
        }
        [menu.native addItem:native];
    }
    static PresentationRect rectangle(const LegacyRect& r) {
        return {double(r[1]), double(r[0]), double(r[3] - r[1]), double(r[2] - r[0])};
    }
    bool background(std::uint32_t token) const {
        if (!primary_window || token == primary_window || windows.at(token).acceptsActivation) return false;
        const auto a = rectangle(logical_bounds.at(token)), b = rectangle(logical_bounds.at(primary_window));
        return a.x <= b.x && a.y <= b.y && a.x + a.width >= b.x + b.width &&
            a.y + a.height >= b.y + b.height && (a.width > b.width || a.height > b.height);
    }
    PresentationPoint logical_point(PresentationPoint host) const {
        // The pointer over the visible menu bar stays in the original menu bar's coordinates (FindWindow's inMenuBar).
        if (layout && !(NSMenu.menuBarVisible && host.y >= 0 && host.y < NSApp.mainMenu.menuBarHeight))
            return layout->to_logical(host);
        return host;
    }
    // Cocoa's global Y axis grows upward from the main display's bottom; the original's grows downward from its top.
    static double main_height() { return CGRectGetHeight(CGDisplayBounds(CGMainDisplayID())); }
    PresentationRect primary_view() const {
        const auto window = windows.at(primary_window);
        const auto content = [window contentRectForFrameRect:window.frame];
        return {content.origin.x, main_height() - NSMaxY(content), content.size.width, content.size.height};
    }
    bool full_screen() const {
        return primary_window && (windows.at(primary_window).styleMask & NSWindowStyleMaskFullScreen) != 0;
    }
    void apply_window_frames() {
        const auto height = main_height();
        for (const auto& [token, window] : windows) {
            // The user owns the primary window's frame; the game never sets it.
            if (token == primary_window) continue;
            if (background(token)) {
                // Retain the original desktop's logical window and pixels for
                // the engine, without covering the macOS desktop around the game.
                [window orderOut:nil];
                continue;
            }
            // Related panels sit where the fit puts their logical rectangle, relative to the primary view.
            const auto host = layout->to_host(rectangle(logical_bounds.at(token)));
            const auto content = NSMakeRect(host.x, height - host.y - host.height, host.width, host.height);
            [window setFrame:[window frameRectForContentRect:content] display:NO];
            auto view = (CMNativeView*)window.contentView;
            view->fitX = 0; view->fitY = 0; view->fitScale = layout->scale; view->letterbox = false;
            view.needsDisplay = YES;
        }
    }
    void invalidate_pointer() {
        pointer_reading.reset();
        pointer_invalidated.store(true);
    }
    // One fit from the primary view's bounds and the committed canvas, for drawing, events, pointer polling and
    // related panels alike. Called whenever either changes, so it holds between a resize and the game's rebuild.
    void refresh_presentation() {
        if (applying_layout) return;
        if (!primary_window) { layout.reset(); publish_geometry(); return; }
        const auto window = windows.at(primary_window);
        const auto view = primary_view();
        if (!(view.width > 0 && view.height > 0)) { publish_geometry(); return; }
        applying_layout = true;
        const auto backing = window.backingScaleFactor > 0 ? window.backingScaleFactor : 1.;
        // Adaptive screens draw their canvas 1:1 (it is the view's size once rebuilt); legacy screens and classic mode
        // scale the 800x600 canvas up to fit the window.
        layout = presentation_fit(rectangle(logical_bounds.at(primary_window)), view, backing, !adaptive);
        auto content = (CMNativeView*)window.contentView;
        content->fitX = layout->host.x - view.x; content->fitY = layout->host.y - view.y;
        content->fitScale = layout->scale; content->letterbox = true;
        content.needsDisplay = YES;
        invalidate_pointer();
        apply_window_frames();
        applying_layout = false;
        publish_geometry();
    }
    GuiCanvas publish_geometry() {
        // Cocoa can deliver a resize notification while adjusting constraints.
        // Keep the previous complete publication until the outer update ends.
        if (publishing_geometry || applying_layout) return geometry_snapshot()->canvas;
        publishing_geometry = true;
        struct Reset { bool& flag; ~Reset() { flag = false; } } reset{publishing_geometry};
        GuiCanvas canvas;
        const auto previous = geometry_snapshot();
        if (primary_window && adaptive) {
            auto window = windows.at(primary_window);
            // The canvas is the view's size in points, one canvas pixel per point (the whole screen in full screen). A
            // live resize or full-screen animation keeps the published canvas until it settles: the game rebuilds once.
            if ((window.inLiveResize || full_screen_transition) && previous->primary == primary_window && previous->adaptive)
                canvas = previous->canvas;
            else {
                const auto size = [window contentRectForFrameRect:window.frame].size;
                canvas = view_canvas(size.width, size.height);
            }
        }
        if (previous->bounds != logical_bounds || previous->canvas != canvas ||
            previous->primary != primary_window || previous->adaptive != adaptive) {
            auto next = std::make_shared<const Geometry>(Geometry{logical_bounds, canvas, primary_window, adaptive});
            { std::lock_guard lock(geometry_mutex); geometry.swap(next); }
            // Release the retired map outside the publication lock.
        }
        return canvas;
    }
    void moved_window(NSWindow* window) {
        if (applying_layout || !primary_window || window != windows.at(primary_window)) return;
        refresh_presentation();
        remember_frame();
    }
    void resized_window(NSWindow* window) {
        if (applying_layout || !primary_window || window != windows.at(primary_window)) return;
        refresh_presentation();
        if (!window.inLiveResize) remember_frame();
    }
    void full_screen_changed(NSWindow* window, bool settled) {
        if (!primary_window || window != windows.at(primary_window)) return;
        full_screen_transition = !settled;
        refresh_presentation();
        if (settled) remember_frame();
        refresh_full_screen_item();
    }
    void refresh_full_screen_item() {
        if (!full_screen_item) return;
        full_screen_item.target = primary_window ? windows.at(primary_window) : nil;
        full_screen_item.enabled = primary_window != 0;
        full_screen_item.title = full_screen() ? @"Exit Full Screen" : @"Enter Full Screen";
    }
    // The window frame and full-screen state, kept in Presentation.plist between launches (only with a preference
    // path: the checks' windows are not remembered). The frame is the one outside full screen.
    std::optional<NSRect> normal_frame;
    bool stored_full_screen = false, full_screen_transition = false, full_screen_restored = false;
    struct PendingSave { std::uint64_t generation = 0, written = 0; };
    std::shared_ptr<PendingSave> pending_save = std::make_shared<PendingSave>();
    NSDictionary* latest_preference = nil;
    void remember_frame() {
        if (preference.empty() || !primary_window) return;
        const auto window = windows.at(primary_window);
        const bool full = full_screen();
        if (!full && !full_screen_transition) normal_frame = window.frame;
        if (!normal_frame) return;
        latest_preference = @{@"Version": @2, @"Frame": NSStringFromRect(*normal_frame), @"FullScreen": @(full)};
        // A drag sends many moves: write once things are quiet for a moment.
        const auto generation = ++pending_save->generation;
        const auto state = pending_save;
        NSDictionary* contents = latest_preference;
        NSString* path = [NSString stringWithUTF8String:preference.c_str()];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 400 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
            if (state->generation != generation) return;
            write_preference(path, contents);
            state->written = generation;
        });
    }
    static void write_preference(NSString* path, NSDictionary* contents) {
        std::error_code error;
        std::filesystem::create_directories(std::filesystem::path(path.fileSystemRepresentation).parent_path(), error);
        NSData* data = [NSPropertyListSerialization dataWithPropertyList:contents format:NSPropertyListXMLFormat_v1_0
            options:0 error:nil];
        if (data) [data writeToFile:path atomically:YES];
    }
    void read_preference() {
        if (preference.empty()) return;
        std::error_code error;
        const auto size = std::filesystem::file_size(preference, error);
        if (error || size > 4096) return;
        NSData* data = [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:preference.c_str()]];
        id value = data ? [NSPropertyListSerialization propertyListWithData:data
            options:NSPropertyListImmutable format:nullptr error:nil] : nil;
        // Version 1 held only an interface scale, which no longer exists: such a file is ignored.
        if (![value isKindOfClass:NSDictionary.class] || ![value[@"Version"] isEqual:@2]) return;
        if ([value[@"Frame"] isKindOfClass:NSString.class]) normal_frame = NSRectFromString(value[@"Frame"]);
        stored_full_screen = [value[@"FullScreen"] isKindOfClass:NSNumber.class] && [value[@"FullScreen"] boolValue];
    }
    // A remembered frame is used only when it is whole, at least the minimum size, fits a screen's usable area and has
    // its title bar on it; otherwise (a corrupt file, a display since removed) the default applies.
    static bool restorable(NSWindow* window, NSRect frame) {
        const auto content = [window contentRectForFrameRect:frame];
        if (!std::isfinite(frame.origin.x) || !std::isfinite(frame.origin.y) || !std::isfinite(frame.size.width) ||
            !std::isfinite(frame.size.height) || content.size.width < 800 - .5 || content.size.height < 600 - .5)
            return false;
        for (NSScreen* screen in NSScreen.screens) {
            const auto area = screen.visibleFrame;
            if (frame.size.width <= area.size.width + .5 && frame.size.height <= area.size.height + .5 &&
                NSContainsRect(NSInsetRect(area, -.5, -.5), frame)) return true;
        }
        return false;
    }
    explicit Impl(std::filesystem::path path) : preference(std::move(path)) {
      @autoreleasepool {
        if (![NSThread isMainThread]) throw std::runtime_error("Native UI requires the macOS main thread");
        [NSApplication sharedApplication];
        // Presentation preferences are separate from original resources/saves.
        // Existing installations without this preference start in Turbo.
        initialize_native_match_speed();
        initialize_native_debugging();
        initialize_new_screens(preference.empty() ? std::filesystem::path{} : preference.parent_path() / "Screens.plist");
        debugging_preference = preference.empty() ? std::filesystem::path{} : preference.parent_path() / "Debugging.plist";
        if (!debugging_preference.empty()) {
            std::error_code error;
            const auto size = std::filesystem::file_size(debugging_preference, error);
            if (!error && size <= 4096) {
                NSData* data = [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:debugging_preference.c_str()]];
                id value = data ? [NSPropertyListSerialization propertyListWithData:data
                    options:NSPropertyListImmutable format:nullptr error:nil] : nil;
                if ([value isKindOfClass:NSDictionary.class] && [value[@"Version"] isEqual:@1] &&
                    [value[@"Debugging"] isKindOfClass:NSNumber.class] && [value[@"Debugging"] isEqual:@YES])
                    debugging_features = all_debug_features;
                if ([value isKindOfClass:NSDictionary.class] && [value[@"Version"] isEqual:@2] &&
                    [value[@"Features"] isKindOfClass:NSNumber.class])
                    debugging_features = [value[@"Features"] unsignedIntValue] & all_debug_features;
            }
        }
        match_speed_preference = preference.empty() ? std::filesystem::path{} :
            preference.parent_path() / "MatchSpeed.plist";
        if (!match_speed_preference.empty()) {
            std::error_code error;
            const auto size = std::filesystem::file_size(match_speed_preference, error);
            if (!error && size <= 4096) {
                NSData* data = [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:match_speed_preference.c_str()]];
                id value = data ? [NSPropertyListSerialization propertyListWithData:data
                    options:NSPropertyListImmutable format:nullptr error:nil] : nil;
                if ([value isKindOfClass:NSDictionary.class] && [value[@"Version"] isEqual:@1] &&
                    [value[@"MatchSpeed"] isKindOfClass:NSNumber.class]) {
                    const auto speed = [value[@"MatchSpeed"] integerValue];
                    if (speed >= 0 && speed <= UINT16_MAX && valid_match_speed(std::uint16_t(speed)))
                        selected_match_speed = std::uint16_t(speed);
                }
            }
        }
        delegate = [CMNativeAppDelegate new];
        delegate->pending = &pending;
        delegate->gameWindows = &windows;
        NSArray<NSString*>* arguments = NSProcessInfo.processInfo.arguments;
        for (NSUInteger i = 1; i < arguments.count; ++i)
            host_arguments.insert(std::filesystem::absolute(arguments[i].fileSystemRepresentation).lexically_normal());
        delegate->hostArguments = &host_arguments;
        delegate->launching = true;
        delegate->launchedWithDocuments = false;
        if (startup_events) {
            delegate->launching = startup_events->delegate->launching;
            delegate->launchedWithDocuments = startup_events->delegate->launchedWithDocuments;
            finished_launch = !delegate->launching;
            UIEvent event{UIEvent::Kind::launch};
            while (startup_events->pending.pop(event)) pending.push_back(std::move(event));
        }
        delegate->refreshPresentation = [this] { refresh_presentation(); };
        delegate->movePresentation = [this](NSWindow* window) { moved_window(window); };
        delegate->resizePresentation = [this](NSWindow* window) { resized_window(window); };
        delegate->fullScreenPresentation = [this](NSWindow* window, bool settled) { full_screen_changed(window, settled); };
        delegate->selectCommand = [this](DirectCommand command) {
            const auto index = std::size_t(command);
            if (index >= direct_command_count || !command_context.ready || !command_context.actions[index]) { NSBeep(); return; }
            UIEvent event{UIEvent::Kind::command};
            event.message = std::uint32_t(command);
            event.command_context = command_context.identity;
            ++command_revision;
            pending.push_back(event);
            command_context = {};
            command_status = "Queued for the original game";
            refresh_commands();
        };
        delegate->selectQuickSave = [this] {
            if (!quick_save_available) { NSBeep(); return; }
            ++command_revision;
            pending.push_back({UIEvent::Kind::quick_save});
            quick_save_available = false;
            command_status = "Quick save requested";
            refresh_commands();
        };
        // Presentation.plist keeps the window frame and full-screen state. It once held an interface scale; there is none
        // any more (the canvas follows the window in points), so an old file is ignored.
        read_preference();
        // One game window: no window tabs (nor their View menu items).
        NSWindow.allowsAutomaticWindowTabbing = NO;
        [NSApp setDelegate:delegate];
        startup_events.reset();
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
      }
    }
    ~Impl() {
        delegate->refreshPresentation = {}; delegate->movePresentation = {};
        delegate->resizePresentation = {}; delegate->fullScreenPresentation = {};
        if (latest_preference && pending_save->written != pending_save->generation) {
            write_preference([NSString stringWithUTF8String:preference.c_str()], latest_preference);
        }
        ++pending_save->generation; // a write still scheduled must not follow a later owner's
        delegate->selectCommand = {}; delegate->selectQuickSave = {};
        for (auto it = modal_order.rbegin(); it != modal_order.rend(); ++it) {
            auto& dialog = dialogs.at(*it);
            if (dialog.session) end_session(dialog.session);
            dialog.session = nil;
        }
        for (const auto& [token, dialog] : dialogs) {
            (void)token;
            ((CMDialogPanel*)dialog.panel)->pending = nullptr;
            [dialog.panel orderOut:nil]; [dialog.panel close];
        }
        for (const auto& [token, event] : events) { (void)token; ReleaseEvent(event); }
        for (const auto& [token, window] : windows) {
            (void)token;
            auto view = (CMNativeView*)window.contentView;
            view->pending = nullptr;
            window.delegate = nil;
            [window orderOut:nil]; [window close];
        }
        if (NSApp.delegate == delegate) { [NSApp setMainMenu:nil]; [NSApp setDelegate:nil]; }
    }
};
// Frames handed from the game thread to main (see present_window).
struct PendingFrames {
    std::mutex mutex;
    std::map<std::uint32_t, std::unique_ptr<PresentationFrame>> pending;
};
struct NativeUI::WorkerQueries {
    std::shared_ptr<PendingFrames> frames = std::make_shared<PendingFrames>();
    bool launched = false;
    std::optional<NativePointerState> pointer;
    std::chrono::steady_clock::time_point pointer_at{};
    std::optional<CommandContext> commands;
    std::string status;
    bool quick_save = false;
    std::uint64_t command_revision = 0;
};
NativeUI::NativeUI(std::filesystem::path preference) : worker_(std::make_unique<WorkerQueries>()) {
    CM_PROFILE_ON_MAIN("NativeUI::NativeUI", [&] {
        if (active_ui) throw std::logic_error("Only one native UI may own AppKit");
        impl_ = std::make_shared<Impl>(std::move(preference));
        active_ui = this;
    });
}
NativeUI::~NativeUI() {
    CM_PROFILE_ON_MAIN("NativeUI::~NativeUI", [&] {
        dismiss_holiday_badge();
        active_ui = nullptr;
        impl_.reset();
    });
}
void NativeUI::notify_holiday_return() {
    CM_PROFILE_ON_MAIN("NativeUI::notify_holiday_return", [] {
        NSApp.dockTile.badgeLabel = @(++pending_holiday_returns).stringValue;
    });
}
void NativeUI::clear_holiday_badge() {
    CM_PROFILE_ON_MAIN("NativeUI::clear_holiday_badge", dismiss_holiday_badge);
}
void NativeUI::show_toast(std::string_view text, double seconds) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::show_toast", [&] { return show_toast(text, seconds); });
    @autoreleasepool {
        NSString* string = [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSISOLatin1StringEncoding];
        if (!string.length || !impl_->toast_anchor) return;
        if (!impl_->toast) impl_->toast = [[CMToastView alloc] initWithFrame:NSZeroRect];
        impl_->toast.text = string;
        impl_->toast_expires = NSProcessInfo.processInfo.systemUptime + seconds;
        impl_->place_toast();
    }
}
GuiCanvas NativeUI::adaptive_canvas(bool enabled) {
    if (!on_main_thread()) {
        const auto snapshot = impl_->geometry_snapshot();
        if (!snapshot->primary || snapshot->adaptive == enabled) return snapshot->canvas;
        // Mode transitions still change the native window style synchronously.
        return CM_PROFILE_ON_MAIN("NativeUI::adaptive_canvas", [&] { return adaptive_canvas(enabled); });
    }
    if (!impl_->primary_window) return {};
    // The window stays resizable in every mode; the mode only decides the canvas and how the fit scales it.
    if (enabled != impl_->adaptive) {
        impl_->adaptive = enabled;
        impl_->refresh_presentation();
    }
    return impl_->publish_geometry();
}
void NativeUI::commit_canvas(GuiCanvas canvas) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::commit_canvas", [&] { return commit_canvas(canvas); });
    if (!impl_->primary_window) return;
    auto& bounds = impl_->logical_bounds.at(impl_->primary_window);
    bounds[2] = bounds[0] + canvas.height;
    bounds[3] = bounds[1] + canvas.width;
    auto view = (CMNativeView*)impl_->windows.at(impl_->primary_window).contentView;
    view->logicalBounds = bounds;
    impl_->invalidate_pointer();
    impl_->delivered_pointer.reset();
    impl_->refresh_presentation();
}
void NativeUI::create_dialog(std::uint32_t token, const DialogDefinition& dialog, const std::vector<DialogItem>& items) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::create_dialog", [&] { return create_dialog(token, dialog, items); });
    @autoreleasepool {
        if (impl_->dialogs.contains(token)) throw std::runtime_error("Duplicate native dialog token");
        const auto& bounds = dialog.bounds;
        const auto height = CGRectGetHeight(CGDisplayBounds(CGMainDisplayID()));
        const NSRect rect = NSMakeRect(bounds[1], height - bounds[2], bounds[3] - bounds[1], bounds[2] - bounds[0]);
        CMDialogPanel* panel = [[CMDialogPanel alloc] initWithContentRect:rect styleMask:NSWindowStyleMaskTitled
            backing:NSBackingStoreBuffered defer:NO];
        panel.collectionBehavior |= NSWindowCollectionBehaviorFullScreenAuxiliary;
        panel->pending = &impl_->pending;
        panel.title = menu_text(dialog.title);
        panel.releasedWhenClosed = NO;
        CMDialogView* view = [[CMDialogView alloc] initWithFrame:NSMakeRect(0, 0, rect.size.width, rect.size.height)];
        panel.contentView = view;
        CMDialogTarget* target = [CMDialogTarget new];
        target->clicked = 0;
        target->toggles = [NSMutableArray array];
        target->values = [NSMutableArray array];
        for (std::size_t n = 0; n < items.size(); ++n) {
            const auto& item = items[n];
            const auto frame = NSMakeRect(item.bounds[1], item.bounds[0], item.bounds[3] - item.bounds[1],
                                          item.bounds[2] - item.bounds[0]);
            NSView* control = nil;
            if (item.kind() == DialogItem::button || item.kind() == DialogItem::check_box ||
                item.kind() == DialogItem::radio_button) {
                NSButton* button = [[NSButton alloc] initWithFrame:frame];
                button.title = menu_text(item.text);
                if (item.kind() == DialogItem::button) button.bezelStyle = NSBezelStyleRounded;
                else [button setButtonType:item.kind() == DialogItem::check_box ? NSButtonTypeSwitch : NSButtonTypeRadio];
                button.tag = NSInteger(n + 1);
                button.enabled = item.enabled();
                button.target = target;
                button.action = @selector(itemAction:);
                if (n == 0) button.keyEquivalent = @"\r";  // item 1 is the default button
                if (item.kind() != DialogItem::button) {
                    [target->toggles addObject:button];
                    [target->values addObject:@(button.state)];
                }
                control = button;
            } else if (item.kind() == DialogItem::static_text) {
                NSTextField* text = [NSTextField labelWithString:menu_text(item.text)];
                text.frame = frame;
                control = text;
            }
            if (control) [view addSubview:control];
        }
        // On the game window's screen: centred over the game window (the
        // DLOG's own place is on the original's 800 x 600 screen).
        for (const auto& [window_token, window] : impl_->windows) {
            if (window_token != impl_->primary_window || !window.visible) continue;
            const auto area = window.frame;
            [panel setFrameOrigin:NSMakePoint(NSMidX(area) - panel.frame.size.width / 2,
                                              NSMidY(area) - panel.frame.size.height / 2)];
            break;
        }
        impl_->dialogs.emplace(token, Impl::Dialog{panel, target, items});
    }
}
bool NativeUI::is_dialog(std::uint32_t token) const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::is_dialog", [&] { return is_dialog(token); });
    return impl_->dialogs.contains(token);
}
void NativeUI::show_dialog(std::uint32_t token) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::show_dialog", [&] { return show_dialog(token); });
    auto& dialog = impl_->dialogs.at(token);
    [dialog.panel makeKeyAndOrderFront:nil];
    // Sessions end in reverse order of their beginning. While an end waits
    // for the service loop to leave its session, begin none; dialog_click
    // comes back here once that has happened.
    if (!dialog.session && impl_->ended_while_serviced.empty()) {
        dialog.session = [NSApp beginModalSessionForWindow:dialog.panel];
        impl_->modal_order.push_back(token);
    }
}
void NativeUI::show_alert(const std::string& title, const std::string& message) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::show_alert", [&] { return show_alert(title, message); });
    NSAlert* alert = [NSAlert new];
    alert.alertStyle = NSAlertStyleCritical;
    alert.messageText = [NSString stringWithUTF8String:title.c_str()];
    alert.informativeText = [NSString stringWithUTF8String:message.c_str()];
    [alert runModal];
}
void NativeUI::beep() {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::beep", [&] { return beep(); });
    NSBeep();
}
bool NativeUI::take_quick_save_request() {
    UIEvent event{UIEvent::Kind::quick_save};
    return impl_->pending.take(event, UIEvent::Kind::quick_save);
}
std::int16_t NativeUI::dialog_click(std::uint32_t token, double timeout_seconds) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::dialog_click", [&] { return dialog_click(token, timeout_seconds); });
    @autoreleasepool {
        auto& dialog = impl_->dialogs.at(token);
        if (!dialog.session) show_dialog(token);
        if (!dialog.session) return 0;
        const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(timeout_seconds);
        for (;;) {
            // Drained inside the service loop's own run of this session: do
            // not re-enter it. Report what is recorded; the caller asks again.
            const bool nested = dialog.session == impl_->serviced_session;
            if (!nested) [NSApp runModalSession:dialog.session];
            if (const auto clicked = dialog.target->clicked) {
                dialog.target->clicked = 0;
                return clicked;
            }
            const auto left = std::chrono::duration<double>(until - std::chrono::steady_clock::now()).count();
            if (left <= 0 || nested) return 0;
            // Sleeps until an event comes for the session (or the time is up).
            [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:left]
                                  inMode:NSModalPanelRunLoopMode dequeue:NO];
        }
    }
}
bool NativeUI::dialog_item_enabled(std::uint32_t token, std::int16_t item) const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::dialog_item_enabled", [&] { return dialog_item_enabled(token, item); });
    const auto& items = impl_->dialogs.at(token).items;
    return item >= 1 && std::size_t(item) <= items.size() && items[std::size_t(item) - 1].enabled();
}
void NativeUI::dispose_dialog(std::uint32_t token) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::dispose_dialog", [&] { return dispose_dialog(token); });
    auto& dialog = impl_->dialogs.at(token);
    if (dialog.session) impl_->end_session(dialog.session);
    std::erase(impl_->modal_order, token);
    ((CMDialogPanel*)dialog.panel)->pending = nullptr;
    [dialog.panel orderOut:nil];
    [dialog.panel close];
    impl_->dialogs.erase(token);
}
void NativeUI::validate_window(std::uint32_t kind, std::uint32_t attributes, const LegacyRect& bounds) {
    if (kind != 13 || (attributes & ~0x03220000u))
        throw std::runtime_error("Original window class or attributes require an additional AppKit mapping");
    if (bounds[2] <= bounds[0] || bounds[3] <= bounds[1]) throw std::runtime_error("Invalid original window bounds");
}
void NativeUI::create_window(std::uint32_t token, std::uint32_t kind, std::uint32_t attributes, const LegacyRect& bounds) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::create_window", [&] { return create_window(token, kind, attributes, bounds); });
    @autoreleasepool {
        if (impl_->windows.contains(token)) throw std::runtime_error("Duplicate native window token");
        validate_window(kind, attributes, bounds);
        const auto height = CGRectGetHeight(CGDisplayBounds(CGMainDisplayID()));
        const NSRect rect = NSMakeRect(bounds[1], height - bounds[2], bounds[3] - bounds[1], bounds[2] - bounds[0]);
        const bool no_activate = (attributes & 0x00020000u) != 0;
        const bool primary = !impl_->primary_window && !no_activate && rect.size.width == 800 && rect.size.height == 600;
        const auto style = primary
            ? NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
            : NSWindowStyleMaskBorderless | (no_activate ? NSWindowStyleMaskNonactivatingPanel : 0);
        CMNativeWindow* window = [[CMNativeWindow alloc] initWithContentRect:rect styleMask:style
            backing:NSBackingStoreBuffered defer:NO];
        window.acceptsActivation = !no_activate;
        window.floatingPanel = NO;
        window.releasedWhenClosed = NO;
        window.hasShadow = primary || (attributes & 0x00200000u) == 0;
        if (primary) window.title = @"reCM 01-02";
        window.hidesOnDeactivate = (attributes & 0x01000000u) != 0;
        window.becomesKeyOnlyIfNeeded = no_activate;
        window.acceptsMouseMovedEvents = YES;
        window.backgroundColor = NSColor.clearColor;
        window.opaque = NO;
        CMNativeView* view = [[CMNativeView alloc] initWithFrame:NSMakeRect(0, 0, rect.size.width, rect.size.height)];
        view->pending = &impl_->pending; view->token = token; view->paintQueued = false;
        view->logicalBounds = bounds;
        view->fitX = 0; view->fitY = 0; view->fitScale = 1; view->letterbox = false;
        window.contentView = view;
        [window makeFirstResponder:view];
        window.delegate = impl_->delegate;
        if (primary) {
            // The user owns this window: the game sets its frame once, here, and never again. It fills the usable
            // screen unless a remembered frame still fits a screen. Native full screen and zoom are AppKit's.
            window.collectionBehavior = (window.collectionBehavior & ~NSWindowCollectionBehaviorFullScreenAuxiliary) |
                NSWindowCollectionBehaviorFullScreenPrimary;
            window.contentMinSize = NSMakeSize(800, 600);
            NSScreen* screen = NSScreen.mainScreen ? NSScreen.mainScreen : NSScreen.screens.firstObject;
            NSRect frame = screen ? screen.visibleFrame : [window frameRectForContentRect:rect];
            if (impl_->normal_frame && Impl::restorable(window, *impl_->normal_frame)) frame = *impl_->normal_frame;
            [window setFrame:frame display:NO];
        } else {
            // Related panels follow the primary window into full screen.
            window.collectionBehavior |= NSWindowCollectionBehaviorFullScreenAuxiliary;
            // Carbon accepts the supplied global bounds, including the original
            // background window's intentional extension beyond desktop edges.
            [window setFrame:[window frameRectForContentRect:rect] display:NO];
        }
        impl_->windows.emplace(token, window);
        impl_->logical_bounds.emplace(token, bounds);
        // The original engine creates one activating 800x600 interface, plus a
        // nonactivating desktop and possible overlays. Keep that logical model.
        if (primary) impl_->primary_window = token;
        impl_->refresh_presentation();
        if (primary) impl_->refresh_full_screen_item();
    }
}
void NativeUI::dispose_window(std::uint32_t token) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::dispose_window", [&] { return dispose_window(token); });
    auto window = impl_->windows.at(token);
    if (window.parentWindow) [window.parentWindow removeChildWindow:window];
    for (NSWindow* child in window.childWindows) [window removeChildWindow:child];
    auto view = (CMNativeView*)window.contentView;
    view->pending = nullptr;
    window.delegate = nil;
    [window orderOut:nil]; [window close];
    impl_->windows.erase(token);
    impl_->logical_bounds.erase(token);
    if (impl_->primary_window == token) {
        impl_->primary_window = 0; impl_->layout.reset();
        impl_->refresh_full_screen_item();
    }
    impl_->invalidate_pointer();
    impl_->refresh_presentation();
    impl_->pending.remove_window(token);
}
void NativeUI::show_window(std::uint32_t token, bool activate) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::show_window", [&] { return show_window(token, activate); });
    auto window = impl_->windows.at(token);
    if (impl_->background(token)) [window orderOut:nil];
    else {
        if (impl_->primary_window && token != impl_->primary_window && !window.parentWindow)
            [impl_->windows.at(impl_->primary_window) addChildWindow:window ordered:NSWindowAbove];
        if (activate && window.acceptsActivation) [window makeKeyAndOrderFront:nil];
        else [window orderFront:nil];
        if (token == impl_->primary_window && impl_->stored_full_screen && !impl_->full_screen_restored) {
            // Last session ended in full screen: return to it once the window is on screen.
            impl_->full_screen_restored = true;
            __weak NSWindow* shown = window;
            dispatch_async(dispatch_get_main_queue(), ^{
                if (shown && !(shown.styleMask & NSWindowStyleMaskFullScreen)) [shown toggleFullScreen:nil];
            });
        }
    }
    CMNativeView* view = (CMNativeView*)window.contentView;
    view.needsDisplay = YES;
    // Original ShowWindow invalidates a newly exposed window even when Quartz
    // defers its physical display (for example with no active display). Queue
    // that invalidation now; drawRect coalesces with the same pending request.
    if (!view->paintQueued && !view.renderedImage) {
        view->paintQueued = true;
        impl_->pending.push_back({UIEvent::Kind::update, token});
    }
    [window displayIfNeeded];
}
LegacyRect NativeUI::window_bounds(std::uint32_t token, bool content) const {
    if (!on_main_thread()) return impl_->geometry_snapshot()->bounds.at(token);
    (void)content; // Native chrome is host-only; guest class-13 bounds stay unchanged.
    return impl_->logical_bounds.at(token);
}
std::int32_t NativeUI::window_number(std::uint32_t token) const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::window_number", [&] { return window_number(token); });
    return impl_->windows.at(token).windowNumber;
}
NativeWindowHit NativeUI::find_window(std::int16_t x, std::int16_t y) const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::find_window", [&] { return find_window(x, y); });
    @autoreleasepool {
        const auto main = CGDisplayBounds(CGMainDisplayID());
        // Classic FindWindow gives the main menu bar precedence over windows.
        const auto menu_height = NSApp.mainMenu.menuBarHeight;
        if (NSMenu.menuBarVisible && menu_height > 0 && x >= CGRectGetMinX(main) && x < CGRectGetMaxX(main) &&
            y >= 0 && y < menu_height) return {1, 0};
        // Ask AppKit for front-to-back order, including non-key plain windows.
        // Native chrome is handled by AppKit. Only guest content participates
        // in the original half-open inContent rectangles.
        for (NSNumber* number in [NSWindow windowNumbersWithOptions:0]) {
            for (const auto& [token, owned] : impl_->windows) {
                if (number.integerValue != owned.windowNumber || !owned.visible || owned.miniaturized) continue;
                const auto bounds = window_bounds(token, true);
                if (x >= bounds[1] && x < bounds[3] && y >= bounds[0] && y < bounds[2]) return {3, token};
            }
        }
        return {0, 0};
    }
}
void NativeUI::set_window_title(std::uint32_t token, const std::string& title) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::set_window_title", [&] { return set_window_title(token, title); });
    @autoreleasepool { impl_->windows.at(token).title = [[NSString alloc] initWithUTF8String:title.c_str()]; }
}
namespace {
// Installs a prepared frame in its window's view and draws it. Main thread only.
void install_frame(NSWindow* window, PresentationFrame frame) {
    @autoreleasepool {
        CMNativeView* view = (CMNativeView*)window.contentView;
        const auto width = CGImageGetWidth(frame.image.get()), height = CGImageGetHeight(frame.image.get());
        view.renderedImage = [[NSImage alloc] initWithCGImage:frame.image.get() size:NSMakeSize(width, height)];
        if (view->sourceImage) CGImageRelease(view->sourceImage);
        view->sourceImage = frame.image.release();
        if (view->nativeBackground) CGImageRelease(view->nativeBackground);
        view->nativeBackground = frame.background.release();
        view->nativeDrawing = std::move(frame.drawing);
        view.needsDisplay = YES;
        [view displayIfNeeded];
        CM_PROFILE_FRAME("Presented frames");
    }
}
}
void NativeUI::present_window(std::uint32_t token, std::uint32_t width, std::uint32_t height,
                              std::uint32_t row_bytes, std::vector<std::uint8_t> argb,
                              std::shared_ptr<const NativeDrawing> native) {
    CM_PROFILE_ZONE("Present window");
    CM_PROFILE_VALUE(token);
    auto frame = prepare_presentation_frame(width, height, row_bytes, std::move(argb), std::move(native));
    if (on_main_thread()) {
        CM_PROFILE_ZONE("AppKit install and display");
        return install_frame(impl_->windows.at(token), std::move(frame));
    }
    // The game thread does not wait for the drawing: a loading screen asks
    // for about 70 frames a second, and waiting for each was a fifth of a New
    // Game. The frame waits in its window's slot; one main-queue block per
    // slot draws whatever frame is there when it runs, so frames main had no
    // time for are dropped and the latest is always drawn. Order with every
    // other main-thread request holds: those are main-queue blocks too, queued
    // after this one, so a capture, resize or close sees this frame first.
    bool post = false;
    {
        std::lock_guard lock(worker_->frames->mutex);
        auto& slot = worker_->frames->pending[token];
        post = !slot;
        slot = std::make_unique<PresentationFrame>(std::move(frame));
    }
    if (!post) return;
    struct Post { std::shared_ptr<PendingFrames> frames; std::weak_ptr<Impl> impl; std::uint32_t token; };
    dispatch_async_f(dispatch_get_main_queue(), new Post{worker_->frames, impl_, token}, [](void* value) {
        const std::unique_ptr<Post> post(static_cast<Post*>(value));
        std::unique_ptr<PresentationFrame> frame;
        {
            std::lock_guard lock(post->frames->mutex);
            const auto found = post->frames->pending.find(post->token);
            if (found == post->frames->pending.end()) return;
            frame = std::move(found->second);
            post->frames->pending.erase(found);
        }
        CM_PROFILE_ZONE("AppKit install and display");
        CM_PROFILE_VALUE(post->token);
        const auto impl = post->impl.lock();
        if (!impl || !frame) return;
        // The window was closed after the frame was handed over.
        const auto window = impl->windows.find(post->token);
        if (window != impl->windows.end()) install_frame(window->second, std::move(*frame));
    });
}
std::vector<std::filesystem::path> NativeUI::save_window_images(const std::filesystem::path& directory) const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::save_window_images", [&] { return save_window_images(directory); });
    @autoreleasepool {
        std::filesystem::create_directories(directory);
        std::vector<std::filesystem::path> paths;
        for (const auto& [token, window] : impl_->windows) {
            CMNativeView* view = (CMNativeView*)window.contentView;
            if (!view.renderedImage) continue;
            const auto image = [view.renderedImage CGImageForProposedRect:nullptr context:nil hints:nil];
            NSBitmapImageRep* bitmap = [[NSBitmapImageRep alloc] initWithCGImage:image];
            NSData* png = [bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
            const auto path = std::filesystem::absolute(directory / ("window-" + std::to_string(token) + ".png"));
            NSError* error = nil;
            if (![png writeToFile:[NSString stringWithUTF8String:path.c_str()] options:NSDataWritingAtomic error:&error])
                throw std::runtime_error("Cannot save native window image: " + std::string(error.localizedDescription.UTF8String));
            paths.push_back(path);
        }
        return paths;
    }
}
std::vector<NativeDisplay> NativeUI::displays() {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::displays", [&] { return displays(); });
    std::uint32_t count = 0;
    std::vector<CGDirectDisplayID> ids(8);
    while (true) {
        // GetMainDevice must still describe a connected main screen while the
        // displays are asleep. The active list can legitimately be empty then.
        const auto error = CGGetOnlineDisplayList(ids.size(), ids.data(), &count);
        if (error != kCGErrorSuccess) throw std::runtime_error("Cannot enumerate native displays: " + std::to_string(error));
        if (!count) throw std::runtime_error("No connected native display is available");
        if (count < ids.size()) break;
        if (ids.size() >= 1024) throw std::runtime_error("Native display count exceeds supported bounds");
        ids.resize(ids.size() * 2);
    }
    std::vector<NativeDisplay> result;
    const auto main = CGMainDisplayID();
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto rect = CGDisplayBounds(ids[i]);
        const std::array<double, 4> values{CGRectGetMinY(rect), CGRectGetMinX(rect), CGRectGetMaxY(rect), CGRectGetMaxX(rect)};
        NativeDisplay display{ids[i], {}, ids[i] == main, CGDisplayIsActive(ids[i]) != 0};
        for (unsigned field = 0; field < 4; ++field) {
            if (!std::isfinite(values[field]) || values[field] < INT16_MIN || values[field] > INT16_MAX)
                throw std::runtime_error("Native display exceeds the original QuickDraw coordinate range");
            display.bounds[field] = std::int16_t(std::lround(values[field]));
        }
        result.push_back(display);
    }
    return result;
}
void NativeUI::initialize_cursor() {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::initialize_cursor", [&] { return initialize_cursor(); });
    @autoreleasepool { [[NSCursor arrowCursor] set]; }
}
void NativeUI::create_cursor(std::uint32_t token, const ColorCursor& cursor) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::create_cursor", [&] { return create_cursor(token, cursor); });
    @autoreleasepool {
        const auto data = CFDataCreate(nullptr, cursor.rgba.data(), cursor.rgba.size());
        const auto provider = CGDataProviderCreateWithCFData(data);
        const auto colors = CGColorSpaceCreateDeviceRGB();
        const auto image = CGImageCreate(16, 16, 8, 32, 64, colors, kCGImageAlphaLast, provider, nullptr, false, kCGRenderingIntentDefault);
        CGColorSpaceRelease(colors); CGDataProviderRelease(provider); CFRelease(data);
        if (!image) throw std::runtime_error("Quartz rejected the original color cursor image");
        NSImage* bitmap = [[NSImage alloc] initWithCGImage:image size:NSMakeSize(16, 16)];
        CGImageRelease(image);
        impl_->cursors.insert_or_assign(token, [[NSCursor alloc] initWithImage:bitmap hotSpot:NSMakePoint(cursor.x, cursor.y)]);
    }
}
void NativeUI::set_cursor(std::uint32_t token) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::set_cursor", [&] { return set_cursor(token); });
    [impl_->cursors.at(token) set];
}
void NativeUI::dispose_cursor(std::uint32_t token) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::dispose_cursor", [&] { return dispose_cursor(token); });
    const auto found = impl_->cursors.find(token);
    if (found == impl_->cursors.end()) throw std::runtime_error("Invalid or double native cursor disposal");
    if (NSCursor.currentCursor == found->second) [[NSCursor arrowCursor] set];
    impl_->cursors.erase(found);
}
NativePointerState NativeUI::pointer_state() const {
    if (!on_main_thread()) {
        const auto now = std::chrono::steady_clock::now();
        if (!impl_->event_pointer && !impl_->pointer_invalidated.load() && worker_->pointer &&
            now - worker_->pointer_at < std::chrono::milliseconds(4)) return *worker_->pointer;
        worker_->pointer = CM_PROFILE_ON_MAIN("NativeUI::pointer_state", [&] { impl_->pointer_reading.reset(); return pointer_state(); });
        worker_->pointer_at = now;
        return *worker_->pointer;
    }
    if (impl_->pointer_invalidated.exchange(false)) impl_->pointer_reading.reset();
    if (impl_->event_pointer && impl_->delivered_pointer) return *impl_->delivered_pointer;
    // Reuse a reading for 4 ms: a hand cannot move or click meaningfully faster.
    const auto now = std::chrono::steady_clock::now();
    if (impl_->pointer_reading && now - impl_->pointer_read_at < std::chrono::milliseconds(4)) return *impl_->pointer_reading;
    const auto point = NSEvent.mouseLocation;
    const auto height = CGRectGetHeight(CGDisplayBounds(CGMainDisplayID()));
    const auto logical = impl_->logical_point({point.x, height - point.y});
    const auto x = impl_->layout ? std::floor(logical.x) : std::round(logical.x);
    const auto y = impl_->layout ? std::floor(logical.y) : std::round(logical.y);
    if (x < INT16_MIN || x > INT16_MAX || y < INT16_MIN || y > INT16_MAX)
        throw std::runtime_error("Native mouse position exceeds original Point coordinates");
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    const bool down = ::Button();
#pragma clang diagnostic pop
    impl_->pointer_reading = NativePointerState{std::int16_t(x), std::int16_t(y), std::uint16_t(::GetCurrentKeyModifiers() | (down ? 0 : 0x80)), down};
    impl_->pointer_read_at = now;
    return *impl_->pointer_reading;
}
std::array<std::uint8_t, 16> NativeUI::key_map() const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::key_map", [&] { return key_map(); });
    std::array<std::uint8_t, 16> result{};
    if (NSApp.isActive) {
        for (unsigned key = 0; key < 128; ++key)
            if (CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, key))
                result[key / 8] |= 1u << (key % 8);
    }
    return result;
}
void NativeUI::pump_native_events(double timeout_seconds, bool until_pending) {
    const auto impl = impl_;
    @autoreleasepool {
        NSDate* deadline = [NSDate dateWithTimeIntervalSinceNow:timeout_seconds];
        while (!until_pending || impl->pending.empty()) {
            NSEvent* native = [NSApp nextEventMatchingMask:NSEventMaskAny
                untilDate:deadline
                inMode:NSDefaultRunLoopMode dequeue:YES];
            if (native) {
                // The squad shortcuts: Command-A (Best XI), Command-H (Recover Players, Remove Unhappiness) and
                // Command-E (Extend All Contracts). Each is taken only while its command is available; a
                // repeat or the key-up of a taken press is swallowed too, as the command empties the context.
                std::optional<DirectCommand> squad_command;
                if (native.type == NSEventTypeKeyDown &&
                    (native.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagShift |
                        NSEventModifierFlagControl | NSEventModifierFlagOption)) == NSEventModifierFlagCommand) {
                    NSString* key = native.charactersIgnoringModifiers.lowercaseString;
                    if ([key isEqualToString:@"a"]) squad_command = DirectCommand::best_xi;
                    else if ([key isEqualToString:@"h"]) squad_command = DirectCommand::recover_players;
                    else if ([key isEqualToString:@"e"]) squad_command = DirectCommand::extend_contracts;
                }
                const bool best_xi_key = squad_command &&
                    ((impl->command_context.ready && impl->command_context.actions[std::size_t(*squad_command)]) ||
                     impl->host_command_keyups.contains(native.keyCode));
                const bool command_key = native.type == NSEventTypeKeyDown && (native.modifierFlags & NSEventModifierFlagCommand) &&
                    (best_xi_key || native.keyCode == 1 || native.keyCode == 31 || native.keyCode == 36 || native.keyCode == 43 || native.keyCode == 33);
                // A host shortcut consumes the entire key gesture. Sending its
                // unmatched key-up to the original nested dialog can terminate
                // filename editing or invoke an unrelated original accelerator.
                if (native.type == NSEventTypeKeyDown) {
                    if (command_key) impl->host_command_keyups.insert(native.keyCode);
                    else impl->host_command_keyups.erase(native.keyCode);
                } else if (native.type == NSEventTypeKeyUp && impl->host_command_keyups.erase(native.keyCode)) continue;
                if (best_xi_key && native.isARepeat) continue;
                if (command_key && native.keyCode != 1 &&
                    (NSProcessInfo.processInfo.systemUptime - native.timestamp > 1.0 || impl->worker_busy())) {
                    impl->command_status = "Refused: shortcut arrived while the game was busy";
                    ++impl->command_revision;
                    impl->refresh_commands(); NSBeep(); continue;
                }
                [NSApp sendEvent:native];
                [NSApp updateWindows];
            }
            if (!native || !until_pending) break;
        }
        // Also refresh at the existing host service boundary: visibleFrame can
        // change with Dock/menu-bar configuration without a window resize.
        impl->publish_geometry();
        impl->expire_toast();
    }
}
void service_native_ui() {
    if (!on_main_thread()) throw std::logic_error("AppKit service must run on main");
    CM_PROFILE_ZONE("AppKit event service (includes idle wait)");
    @autoreleasepool {
        [NSApplication sharedApplication];
        if (active_ui) {
            // Modal sessions belong to the host. Servicing them never calls
            // original game code; their actions only record the chosen item.
            const auto impl = active_ui->impl_;
            if (!impl->modal_order.empty()) {
                const auto session = impl->dialogs.at(impl->modal_order.back()).session;
                {
                    // Also on an exception out of an AppKit handler: a session
                    // left marked would refuse every later click and dispose.
                    struct Serviced {
                        NativeUI::Impl& impl;
                        ~Serviced() {
                            impl.serviced_session = nil;
                            for (const auto ended : std::exchange(impl.ended_while_serviced, {})) [NSApp endModalSession:ended];
                        }
                    } serviced{*impl};
                    impl->serviced_session = session;
                    [NSApp runModalSession:session];
                }
                impl->publish_geometry();
                [NSApp nextEventMatchingMask:NSEventMaskAny
                    untilDate:[NSDate dateWithTimeIntervalSinceNow:0.008]
                    inMode:NSModalPanelRunLoopMode dequeue:NO];
                return;
            }
            active_ui->pump_native_events(0.008, false);
        } else {
            // Install the game's delegate before consuming application input.
            // In particular, Finder documents must not be sent to a nil
            // delegate while run_probe is still loading the original program.
            service_main_queue();
        }
    }
}
void NativeUI::finish_launch() {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::finish_launch", [&] { finish_launch(); });
    if (!impl_->finished_launch) {
        impl_->finished_launch = true;
        [NSApp finishLaunching];
    }
    // App Nap previously stretched the cooperative pump's waits by 2–4x
    // while hidden. Keep the active career (including its worker) eligible
    // to run; the system may still sleep when idle.
    static id activity = [NSProcessInfo.processInfo
        beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep
        reason:@"The game is processing an active career"];
    (void)activity;
}
bool NativeUI::poll(UIEvent& event, double timeout_seconds, bool throttled) {
    if (!on_main_thread()) {
        // Also establishes the active-career activity if the bootstrap
        // delegate already received applicationDidFinishLaunching.
        if (!worker_->launched) { finish_launch(); worker_->launched = true; }
        // The main loop already translates AppKit events. Wait on a value
        // queue, not on the UI thread, and keep game callbacks on this owner.
        if (!impl_->event_pointer) {
            impl_->worker_waiting.store(true);
            const bool received = impl_->pending.pop(event, timeout_seconds);
            impl_->worker_resumed_at.store(NSProcessInfo.processInfo.systemUptime);
            impl_->worker_waiting.store(false);
            if (received) impl_->pointer_invalidated.store(true);
            return received;
        }
        return CM_PROFILE_ON_MAIN("NativeUI::poll", [&] { return poll(event, timeout_seconds, throttled); });
    }
    @autoreleasepool {
        finish_launch();
        const auto now = std::chrono::steady_clock::now();
        if (throttled && timeout_seconds <= 0 && impl_->pending.empty() && now - impl_->pumped_at < std::chrono::milliseconds(2)) return false;
        impl_->pumped_at = now;
        pump_native_events(timeout_seconds, true);
        if (impl_->pending.empty()) return false;
        // New input: the next pointer query reads the window server again, so
        // Button/GetMouse agree with the event the game is about to receive.
        impl_->pointer_reading.reset();
        if (impl_->event_pointer && impl_->pending.front().kind == UIEvent::Kind::mouse_down) {
            const auto& click = impl_->pending.front();
            if (!impl_->delivered_pointer || impl_->delivered_pointer->x != click.x || impl_->delivered_pointer->y != click.y) {
                // A test device moves before pressing. Return the original
                // mouse-moved OS event first, leaving the click in queue. The
                // game's next GetMouse (before WaitNextEvent) then sees the new
                // coordinates before it handles the press. Merely peeking the
                // AppKit queue races with clicks arriving inside WaitNextEvent.
                impl_->delivered_pointer = NativePointerState{click.x, click.y,
                    std::uint16_t(click.modifiers | 0x80), false};
                event = click;
                event.kind = UIEvent::Kind::mouse_moved;
                event.message = 0xfa000000;
                event.button = 0;
                event.modifiers |= 0x80;
                return true;
            }
        }
        if (impl_->event_pointer && impl_->pending.front().kind == UIEvent::Kind::mouse_up) {
            // UI drivers may inject press/release one millisecond apart. The
            // game's polling loop can consume both before its next UI update.
            // Model an 80 ms test gesture, without changing simulation clocks,
            // normal input, or queue order. Never wait beyond the caller's wait.
            const auto remaining = impl_->validation_release_after - std::chrono::steady_clock::now();
            if (remaining > std::chrono::steady_clock::duration::zero()) {
                if (timeout_seconds > 0)
                    std::this_thread::sleep_for(std::min(std::chrono::duration<double>(remaining),
                                                        std::chrono::duration<double>(timeout_seconds)));
                if (std::chrono::steady_clock::now() < impl_->validation_release_after) return false;
            }
        }
        if (!impl_->pending.pop(event)) return false;
        if (impl_->event_pointer && (event.kind == UIEvent::Kind::mouse_down ||
                                    event.kind == UIEvent::Kind::mouse_up ||
                                    event.kind == UIEvent::Kind::mouse_moved)) {
            impl_->delivered_pointer = NativePointerState{event.x, event.y, event.modifiers,
                event.kind == UIEvent::Kind::mouse_down && event.button == 1};
            if (event.kind == UIEvent::Kind::mouse_down)
                impl_->validation_release_after = std::chrono::steady_clock::now() + std::chrono::milliseconds(80);
        }
        return true;
    }
}
void NativeUI::begin_event(std::uint32_t token, std::uint32_t event_class, std::uint32_t kind, const UIEvent& input) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::begin_event", [&] { return begin_event(token, event_class, kind, input); });
    EventRef event = nullptr;
    auto error = CreateEvent(nullptr, event_class, kind, GetCurrentEventTime(), 0, &event);
    if (error) throw std::runtime_error("Cannot create native Carbon event: " + std::to_string(error));
    const UInt32 modifiers = input.modifiers & 0x1f00;
    error = SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
    if (!error && input.button) error = SetEventParameter(event, kEventParamMouseButton, typeMouseButton, sizeof(input.button), &input.button);
    if (!error && input.kind == UIEvent::Kind::wheel)
        error = SetEventParameter(event, kEventParamMouseWheelDelta, typeSInt32, sizeof(input.wheel_delta), &input.wheel_delta);
    if (error) { ReleaseEvent(event); throw std::runtime_error("Cannot set native event parameter: " + std::to_string(error)); }
    impl_->events.emplace(token, event);
}
void NativeUI::end_event(std::uint32_t token) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::end_event", [&] { return end_event(token); });
    ReleaseEvent(impl_->events.at(token)); impl_->events.erase(token);
}
NativeEventParameter NativeUI::event_parameter(std::uint32_t token, std::uint32_t name,
                                               std::uint32_t type, std::uint32_t size, bool data) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::event_parameter", [&] { return event_parameter(token, name, type, size, data); });
    NativeEventParameter result;
    std::array<std::uint8_t, 8> native{};
    ByteCount actual_size = UINT32_MAX;
    result.error = GetEventParameter(impl_->events.at(token), name, type, &result.type,
        data ? std::min<std::uint32_t>(size, native.size()) : size, &actual_size, data ? native.data() : nullptr);
    if (actual_size > UINT32_MAX) throw std::runtime_error("Native event parameter exceeds the original size range");
    result.size = std::uint32_t(actual_size);
    if (result.error || !data) return result;
    // Only scalar input parameters are registered above. Let the native event
    // manager validate sizes, missing parameters, and coercions before encoding.
    std::uint32_t value = 0;
    if (result.size == 2 && result.type == typeMouseButton) {
        std::uint16_t button; std::memcpy(&button, native.data(), 2); value = button;
    } else if (result.size == 4 && (result.type == typeUInt32 || result.type == typeSInt32))
        std::memcpy(&value, native.data(), 4);
    else throw std::runtime_error("Native event parameter type needs an original ABI mapping");
    result.bytes.resize(result.size);
    for (unsigned i = 0; i < result.size; ++i) result.bytes[result.size - 1 - i] = std::uint8_t(value >> (i * 8));
    return result;
}
bool NativeUI::take_window_paint(UIEvent& event) {
    return impl_->pending.take(event, UIEvent::Kind::update);
}
void NativeUI::flush_events(std::uint16_t which, std::uint16_t stop) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::flush_events", [&] { return flush_events(which, stop); });
    @autoreleasepool {
        if (impl_->pending.flush(which, stop)) return;
        NSMutableArray<NSEvent*>* preserved = [NSMutableArray array];
        bool finished = false;
        for (unsigned count = 0; count < 10000; ++count) {
            NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:NSDate.distantPast
                                                 inMode:NSDefaultRunLoopMode dequeue:YES];
            if (!event) { finished = true; break; }
            const auto mask = native_event_mask(event);
            if (mask & stop) { [NSApp postEvent:event atStart:YES]; finished = true; break; }
            if (!(mask & which)) [preserved addObject:event];
        }
        for (NSEvent* event in preserved.reverseObjectEnumerator) [NSApp postEvent:event atStart:YES];
        if (!finished) throw std::runtime_error("Native event flush exceeded its bounded queue snapshot");
    }
}
void NativeUI::create_menu(std::uint32_t token, const MenuDefinition& menu) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::create_menu", [&] { return create_menu(token, menu); });
    impl_->menus_edited = true;
    ++impl_->command_revision;
    @autoreleasepool {
        if (impl_->menus.contains(token)) throw std::runtime_error("Duplicate native menu token");
        const bool application = menu.title == std::string(1, char(0x14));
        NSMenu* native = [[NSMenu alloc] initWithTitle:application ? @"CM 01/02" : menu_text(menu.title)];
        native.autoenablesItems = NO;
        impl_->menus.emplace(token, Impl::Menu{native, menu.id, menu.enabled});
        for (const auto& item : menu.items) impl_->append(token, item);
        if (application) {
            // Carbon supplies an application Quit command in addition to an
            // old MENU resource's File/Quit. The game removes that duplicate.
            NSMenuItem* quit = [[NSMenuItem alloc] initWithTitle:@"Quit CM 01/02"
                action:@selector(originalQuitAction:) keyEquivalent:@"q"];
            quit.target = impl_->delegate;
            [native addItem:quit];
            impl_->commands[{token, std::uint16_t(native.numberOfItems)}] = quit_command;
        }
    }
}
void NativeUI::set_menu_bar(const std::vector<std::uint32_t>& menus) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::set_menu_bar", [&] { return set_menu_bar(menus); });
    impl_->menus_edited = true;
    ++impl_->command_revision;
    @autoreleasepool {
        // AppKit permits only one parent for a submenu. Original SetMenuBar
        // can reinstall the same handles, so detach them before rebuilding.
        for (NSMenuItem* old in NSApp.mainMenu.itemArray) old.submenu = nil;
        NSMenu* bar = [[NSMenu alloc] initWithTitle:@""];
        bar.autoenablesItems = NO;
        for (auto token : menus) {
            const auto& menu = impl_->menus.at(token);
            NSMenuItem* top = [[NSMenuItem alloc] initWithTitle:menu.native.title action:nil keyEquivalent:@""];
            top.enabled = menu.enabled;
            top.submenu = menu.native;
            [bar addItem:top];
        }
        // Native full screen (the green button does the same; option-click or a title-bar double-click zooms).
        NSMenuItem* view_top = [[NSMenuItem alloc] initWithTitle:@"View" action:nil keyEquivalent:@""];
        NSMenu* view_menu = [[NSMenu alloc] initWithTitle:@"View"];
        view_menu.autoenablesItems = NO;
        impl_->full_screen_item = [[NSMenuItem alloc] initWithTitle:@"Enter Full Screen"
            action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
        impl_->full_screen_item.keyEquivalentModifierMask = NSEventModifierFlagControl | NSEventModifierFlagCommand;
        impl_->full_screen_item.identifier = @"toggle_full_screen";
        [view_menu addItem:impl_->full_screen_item];
        impl_->refresh_full_screen_item();
        view_top.submenu = view_menu; [bar addItem:view_top];
        NSMenuItem* game_top = [[NSMenuItem alloc] initWithTitle:@"Game" action:nil keyEquivalent:@""];
        impl_->direct_menu = [[NSMenu alloc] initWithTitle:@"Game"];
        impl_->direct_menu.autoenablesItems = NO;
        NSArray<NSString*>* command_titles = @[@"Continue Game", @"Save Game…", @"Load Game…", @"Game Options…", @"Back or Cancel", @"", @"", @""];
        NSArray<NSString*>* command_keys = @[@"\r", @"", @"o", @",", @"[", @"a", @"h", @"e"];
        for (std::size_t i = 0; i < direct_command_count; ++i) {
            NSMenuItem* item = [[NSMenuItem alloc] initWithTitle:command_titles[i] action:@selector(directCommandAction:) keyEquivalent:command_keys[i]];
            item.tag = i; item.target = impl_->delegate;
            item.identifier = [NSString stringWithUTF8String:std::string(direct_command_names[i]).c_str()];
            item.keyEquivalentModifierMask = NSEventModifierFlagCommand;
            [impl_->direct_menu addItem:item];
        }
        NSMenuItem* quick = [[NSMenuItem alloc] initWithTitle:@"Save to Last File" action:@selector(quickSaveAction:) keyEquivalent:@"s"];
        quick.tag = 102; quick.target = impl_->delegate; quick.identifier = @"quick_save";
        quick.keyEquivalentModifierMask = NSEventModifierFlagCommand;
        [impl_->direct_menu addItem:quick];
        NSMenuItem* status = [[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""];
        status.tag = 100; [impl_->direct_menu addItem:status];
        NSMenuItem* load_help = [[NSMenuItem alloc] initWithTitle:@"Load: start screen only; save and quit first" action:nil keyEquivalent:@""];
        load_help.tag = 101; [impl_->direct_menu addItem:load_help];
        game_top.submenu = impl_->direct_menu; [bar addItem:game_top];
        impl_->refresh_commands();
        impl_->refresh_presentation();
        if (impl_->event_pointer) {
            NSMenuItem* top = [[NSMenuItem alloc] initWithTitle:@"Validation" action:nil keyEquivalent:@""];
            NSMenu* menu = [[NSMenu alloc] initWithTitle:@"Validation"];
            NSMenuItem* click = [[NSMenuItem alloc] initWithTitle:@"Click at position…"
                action:@selector(validationClick:) keyEquivalent:@""];
            click.target = impl_->delegate;
            [menu addItem:click];
            NSMenuItem* move = [[NSMenuItem alloc] initWithTitle:@"Move to position…"
                action:@selector(validationMove:) keyEquivalent:@""];
            move.target = impl_->delegate;
            [menu addItem:move];
            top.submenu = menu;
            [bar addItem:top];
        }
        impl_->menu_bar = menus;
        [NSApp setMainMenu:bar];
    }
}
std::uint32_t NativeUI::menu_key(std::uint8_t key) const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::menu_key", [&] { return menu_key(key); });
    @autoreleasepool {
        if (!key) return 0;
        NSString* equivalent = [menu_text(std::string(1, char(key))) lowercaseString];
        for (const auto token : impl_->menu_bar) {
            const auto& menu = impl_->menus.at(token);
            if (!menu.enabled) continue;
            for (NSMenuItem* item in menu.native.itemArray) {
                if (item.enabled && !item.separatorItem &&
                    [item.keyEquivalent isEqualToString:equivalent])
                    return std::uint32_t(item.tag);
            }
        }
        return 0;
    }
}
void NativeUI::update_commands(const CommandContext& context, std::string_view status, bool quick_save_available) {
    if (!on_main_thread()) {
        const auto revision = impl_->command_revision.load();
        if (worker_->commands == context && worker_->status == status && worker_->quick_save == quick_save_available &&
            worker_->command_revision == revision) return;
        CM_PROFILE_ON_MAIN("NativeUI::update_commands", [&] { update_commands(context, status, quick_save_available); });
        worker_->commands = context; worker_->status = status; worker_->quick_save = quick_save_available;
        worker_->command_revision = revision;
        return;
    }
    if (!impl_->menus_edited && impl_->command_context == context && impl_->command_status == status &&
        impl_->quick_save_available == quick_save_available) return;
    impl_->menus_edited = false;
    impl_->command_context = context;
    impl_->quick_save_available = quick_save_available;
    impl_->command_status = status;
    impl_->refresh_commands();
}
bool NativeUI::menu_selection_enabled(std::uint32_t selection) const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::menu_selection_enabled", [&] { return menu_selection_enabled(selection); });
    const auto id = std::int16_t(selection >> 16);
    const auto item = std::uint16_t(selection);
    for (const auto token : impl_->menu_bar) {
        const auto& menu = impl_->menus.at(token);
        if (menu.id == id && menu.enabled && item && item <= menu.native.numberOfItems) {
            NSMenuItem* entry = [menu.native itemAtIndex:item - 1];
            return entry.enabled && !entry.separatorItem;
        }
    }
    return false;
}
void NativeUI::set_menu_item_enabled(std::uint32_t token, std::uint16_t item, bool enabled) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::set_menu_item_enabled", [&] { return set_menu_item_enabled(token, item, enabled); });
    impl_->menus_edited = true;
    ++impl_->command_revision;
    auto& menu = impl_->menus.at(token);
    if (!item) {
        menu.enabled = enabled;
        for (NSMenuItem* top in NSApp.mainMenu.itemArray) if (top.submenu == menu.native) top.enabled = enabled;
    } else if (item <= menu.native.numberOfItems) {
        NSMenuItem* entry = [menu.native itemAtIndex:item - 1];
        if (!entry.separatorItem) entry.enabled = enabled;
    }
}
std::optional<std::pair<std::uint32_t, std::uint16_t>> NativeUI::find_menu_command(
    std::uint32_t menu, std::uint32_t command, std::uint32_t index) const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::find_menu_command", [&] { return find_menu_command(menu, command, index); });
    if (!index) return {};
    const auto targets = menu ? std::vector<std::uint32_t>{menu} : impl_->menu_bar;
    for (auto token : targets) {
        const auto count = impl_->menus.at(token).native.numberOfItems;
        for (std::uint16_t item = 1; item <= count; ++item) {
            const auto found = impl_->commands.find({token, item});
            if (found != impl_->commands.end() && found->second == command && --index == 0)
                return std::pair{token, item};
        }
    }
    return {};
}
void NativeUI::delete_menu_item(std::uint32_t menu, std::uint16_t item) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::delete_menu_item", [&] { return delete_menu_item(menu, item); });
    impl_->menus_edited = true;
    ++impl_->command_revision;
    @autoreleasepool {
        auto& entry = impl_->menus.at(menu);
        if (!item || item > entry.native.numberOfItems) return;
        [entry.native removeItemAtIndex:item - 1];
        std::map<std::pair<std::uint32_t, std::uint16_t>, std::uint32_t> commands;
        for (const auto& [key, command] : impl_->commands) {
            if (key.first != menu || key.second < item) commands[key] = command;
            else if (key.second > item) commands[{menu, std::uint16_t(key.second - 1)}] = command;
        }
        impl_->commands = std::move(commands);
        for (NSInteger index = 0; index < entry.native.numberOfItems; ++index) {
            NSMenuItem* native = [entry.native itemAtIndex:index];
            if (native.action == @selector(originalMenuAction:))
                native.tag = (std::uint32_t(std::uint16_t(entry.id)) << 16) | (index + 1);
        }
    }
}
void NativeUI::append_menu_item(std::uint32_t menu, const MenuItem& item) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::append_menu_item", [&] { return append_menu_item(menu, item); });
    impl_->menus_edited = true;
    ++impl_->command_revision;
    @autoreleasepool { impl_->append(menu, item); }
}
std::uint16_t NativeUI::count_menu_items(std::uint32_t menu) const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::count_menu_items", [&] { return count_menu_items(menu); });
    return impl_->menus.at(menu).native.numberOfItems;
}
std::string NativeUI::menu_item_text(std::uint32_t menu, std::uint16_t item) const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::menu_item_text", [&] { return menu_item_text(menu, item); });
    @autoreleasepool {
        NSMenu* native = impl_->menus.at(menu).native;
        if (!item || item > native.numberOfItems) throw std::runtime_error("Invalid menu item index");
        NSMenuItem* entry = [native itemAtIndex:item - 1];
        if (entry.isSeparatorItem) return "-";
        NSData* data = [entry.title dataUsingEncoding:NSMacOSRomanStringEncoding];
        if (!data) throw std::runtime_error("Native menu text cannot be represented in the original encoding");
        return {static_cast<const char*>(data.bytes), data.length};
    }
}
double NativeUI::presentation_scale() const {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::presentation_scale", [&] { return presentation_scale(); });
    return impl_->layout ? impl_->layout->scale : 1;
}
std::string NativeUI::window_request(std::string_view action, int width, int height) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::window_request", [&] { return window_request(action, width, height); });
    if (!impl_->primary_window) throw std::runtime_error("no game window");
    const auto window = impl_->windows.at(impl_->primary_window);
    const bool full = (window.styleMask & NSWindowStyleMaskFullScreen) != 0;
    if (action == "zoom") [window zoom:nil];
    else if (action == "size") {
        if (width < 1 || height < 1 || width > 20000 || height > 20000) throw std::runtime_error("size needs a width and a height");
        // Keep the top-left corner, as a drag of the bottom-right corner would.
        const auto frame = window.frame;
        auto next = [window frameRectForContentRect:NSMakeRect(0, 0, width, height)];
        next.origin = NSMakePoint(frame.origin.x, NSMaxY(frame) - next.size.height);
        [window setFrame:next display:YES];
    } else if (action == "fullscreen-on" || action == "fullscreen-off") {
        if (full != (action == "fullscreen-on")) [window toggleFullScreen:nil];
    } else if (action != "report") throw std::runtime_error("unknown window request");
    const auto content = [window contentRectForFrameRect:window.frame];
    const auto bounds = impl_->logical_bounds.at(impl_->primary_window);
    const auto canvas = impl_->geometry_snapshot()->canvas;
    char text[512];
    std::snprintf(text, sizeof text, "content %.1f %.1f %.1f %.1f; canvas %d %d; published %d %d; fit %.2f %.2f %.2f %.2f scale %.4f; "
                  "%s; %s; backing %.0f", content.origin.x, content.origin.y, content.size.width, content.size.height,
                  bounds[3] - bounds[1], bounds[2] - bounds[0], canvas.width, canvas.height,
                  impl_->layout ? impl_->layout->host.x : 0., impl_->layout ? impl_->layout->host.y : 0.,
                  impl_->layout ? impl_->layout->host.width : 0., impl_->layout ? impl_->layout->host.height : 0.,
                  impl_->layout ? impl_->layout->scale : 0., full ? "full screen" : "windowed",
                  impl_->adaptive ? "adaptive" : "legacy", window.backingScaleFactor);
    return text;
}
void NativeUI::redraw_menu_bar() {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::redraw_menu_bar", [&] { return redraw_menu_bar(); });
    @autoreleasepool { [NSApp.mainMenu update]; }
}
void NativeUI::set_menu_item_text(std::uint32_t menu, std::uint16_t item, const std::string& text) {
    if (!on_main_thread()) return CM_PROFILE_ON_MAIN("NativeUI::set_menu_item_text", [&] { return set_menu_item_text(menu, item, text); });
    impl_->menus_edited = true;
    ++impl_->command_revision;
    @autoreleasepool {
        NSMenu* native = impl_->menus.at(menu).native;
        if (!item || item > native.numberOfItems) return; // Original preparation may refer to a removed Quit item.
        NSMenuItem* entry = [native itemAtIndex:item - 1];
        if (entry.isSeparatorItem) {
            if (text != "-") throw std::runtime_error("Changing a menu separator into an item requires rebuilding its action");
            return;
        }
        entry.title = menu_text(text);
        if (entry.attributedTitle.length)
            entry.attributedTitle = [[NSAttributedString alloc] initWithString:entry.title
                attributes:[entry.attributedTitle attributesAtIndex:0 effectiveRange:nullptr]];
    }
}
}
