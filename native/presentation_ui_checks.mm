#include "ui_bridge.hpp"
#import <AppKit/AppKit.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <unistd.h>

// A menu chosen with the mouse has a non-key currentEvent. Calling isARepeat
// on it raises in AppKit; a sendAction with a nil currentEvent misses that bug.
@interface CMMenuCheckApplication : NSApplication
@property(nonatomic, strong) NSEvent* menuTestEvent;
@end
@implementation CMMenuCheckApplication
- (NSEvent*)currentEvent { return self.menuTestEvent ? self.menuTestEvent : [super currentEvent]; }
@end

using namespace cm::aot;
namespace {
void require(bool ok, const char* text) { if (!ok) throw std::runtime_error(text); }
NSMenuItem* named(NSMenu* menu, NSString* identifier) {
    for (NSMenuItem* item in menu.itemArray) {
        if ([item.identifier isEqualToString:identifier]) return item;
        if (item.submenu) if (auto found = named(item.submenu, identifier)) return found;
    }
    return nil;
}
void drain(NativeUI& ui) { UIEvent event{UIEvent::Kind::update}; for (int i = 0; i < 64 && ui.poll(event,0); ++i) {} }

void best_xi_menu(CMMenuCheckApplication* app) {
    NativeUI ui;
    ui.set_menu_bar({});
    drain(ui);
    auto item = named(NSApp.mainMenu,@"best_xi");
    require(item && item.hidden && !item.enabled, "Best XI exposed outside a squad");
    CommandContext context;
    context.ready = true; context.identity = 4321;
    context.actions[std::size_t(DirectCommand::best_xi)] = 30004;
    context.best_xi_title = "Melhor 11";
    const auto key = [&](bool repeat) {
        return [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:NSEventModifierFlagCommand
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:0 context:nil
            characters:@"a" charactersIgnoringModifiers:@"a" isARepeat:repeat keyCode:0];
    };
    ui.update_commands(context,"Ready");
    require(item.enabled && !item.hidden && [item.title isEqualToString:@"Melhor 11"] &&
        [item.keyEquivalent isEqualToString:@"a"] && item.keyEquivalentModifierMask == NSEventModifierFlagCommand,
        "Best XI lost its localized title or Command-A equivalent");
    app.menuTestEvent = key(false);
    require([NSApp.mainMenu performKeyEquivalent:app.menuTestEvent], "Command-A did not activate Best XI");
    app.menuTestEvent = nil;
    UIEvent event{UIEvent::Kind::update};
    require(ui.poll(event,0) && event.kind == UIEvent::Kind::command &&
        event.message == std::uint32_t(DirectCommand::best_xi) && event.command_context == context.identity,
        "Command-A lost its queued game command/context");
    require(!item.enabled && !ui.poll(event,0), "Command-A queued duplicate selection");
    ui.update_commands(context,"Ready");
    app.menuTestEvent = key(true);
    [NSApp.mainMenu performKeyEquivalent:app.menuTestEvent];
    app.menuTestEvent = nil;
    require(!ui.poll(event,0), "Repeated Command-A selected the team again");
    ui.update_commands({},"Dialog");
    require(item.hidden && !item.enabled && ![NSApp.mainMenu performKeyEquivalent:key(false)] && !ui.poll(event,0),
        "Best XI captured Command-A outside the squad");
    context.best_xi_title = "B\344sta elvan"; // Existing Swedish game encoding.
    ui.update_commands(context,"Ready");
    require([item.title isEqualToString:@"Bästa elvan"], "Best XI native title used the wrong game encoding");
}
}
int main(int argc, char** argv) {
    @autoreleasepool {
        auto app = (CMMenuCheckApplication*)[CMMenuCheckApplication sharedApplication];
        if (argc == 2 && std::string_view(argv[1]) == "--best-xi-menu") {
            try { best_xi_menu(app); std::cout << "Best XI native menu/shortcut checks passed\n"; return 0; }
            catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
        }
        if (argc != 1) return 2;
        auto pattern = (std::filesystem::temp_directory_path() / "cm-presentation-XXXXXX").string();
        if (!mkdtemp(pattern.data())) return 2;
        const std::filesystem::path temporary(pattern), preference = temporary / "candidate/Presentation.plist";
        try {
            {
                NativeUI ui(preference);
                MenuDefinition menu; menu.id = 2; menu.title = "File"; menu.enabled = true;
                MenuItem save; save.text = "Save"; save.key = 'S'; save.enabled = true;
                menu.items.push_back(save);
                ui.create_menu(7, menu);
                ui.create_window(10,13,0x02220000,{-20,-20,1600,2400});
                ui.show_window(10,false);
                ui.create_window(11,13,0x02200000,{200,100,800,900});
                ui.show_window(11,true);
                for (int i = 0; i < 2; ++i) {
                    ui.set_menu_bar({7});
                    // There is no interface scale to choose: no View menu, no scale items.
                    require(!named(NSApp.mainMenu,@"set_interface_scale.125") && !named(NSApp.mainMenu,@"set_interface_scale.fit") &&
                        ![NSApp.mainMenu itemWithTitle:@"View"], "An interface scale menu is still offered");
                    require(named(NSApp.mainMenu,@"continue_game") && !named(NSApp.mainMenu,@"continue_game").enabled,
                        "Uninitialized game command must be disabled");
                }
                drain(ui);
                NSWindow* window = [NSApp windowWithWindowNumber:ui.window_number(11)];
                require(window != nil, "Missing scaled native window");
                const auto chrome = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable;
                require((window.styleMask & chrome) == chrome && window.hasShadow &&
                    [window.title isEqualToString:@"reCM 01-02"] &&
                    [window standardWindowButton:NSWindowCloseButton] &&
                    [window standardWindowButton:NSWindowMiniaturizeButton], "Primary window lacks native chrome");
                NSWindow* desktop = [NSApp windowWithWindowNumber:ui.window_number(10)];
                require(desktop && !desktop.visible, "Original desktop still covers the macOS desktop");
                ui.show_window(10,false);
                require(!desktop.visible, "Repeated ShowWindow exposed the desktop backdrop");
                // The classic canvas is shown 1:1 in points (or reduced to fit a display too small for it).
                const auto scale = ui.presentation_scale();
                require(scale <= 1 && window.contentView.bounds.size.width == 800 * scale &&
                    window.contentView.bounds.size.height == 600 * scale &&
                    window.frame.size.height > window.contentView.bounds.size.height && !desktop.visible,
                    "Native title bar changed the game content size");
                if (scale < 1) require(NSContainsRect(window.screen.visibleFrame, window.frame), "Fit left native chrome outside the usable screen");
                const auto visible = window.screen.visibleFrame;
                const auto fitted = window.frame;
                // Half way from where it is to the middle of the usable screen: still inside it, so nothing clamps the drag.
                const auto dx = std::round((NSMidX(visible) - fitted.size.width / 2 - fitted.origin.x) / 2);   // whole points: placement snaps to device pixels
                const auto dy = std::round((NSMidY(visible) - fitted.size.height / 2 - fitted.origin.y) / 2);
                [window setFrameOrigin:NSMakePoint(fitted.origin.x + dx, fitted.origin.y + dy)];
                ui.create_window(12,13,0x02220000,{300,300,360,420});
                ui.dispose_window(12);
                require(std::abs(window.frame.origin.x - fitted.origin.x - dx) < 1e-6 &&
                    std::abs(window.frame.origin.y - fitted.origin.y - dy) < 1e-6,
                    "Opening a panel recentered a dragged window");
                require(ui.find_window(-10,-10).window == 0, "Hidden desktop backdrop still receives input");
                // Dragging the host window moves related panels and the input
                // inverse, without changing the original window rectangles.
                ui.create_window(12,13,0x02220000,{300,300,360,420});
                ui.show_window(12,false);
                NSWindow* overlay = [NSApp windowWithWindowNumber:ui.window_number(12)];
                require(overlay.parentWindow == window && overlay.styleMask == NSWindowStyleMaskNonactivatingPanel,
                    "Related panel gained chrome or was not attached to the primary window");
                const auto overlay_origin = overlay.frame.origin;
                const auto origin = window.frame.origin;
                [window setFrameOrigin:NSMakePoint(origin.x + 20, origin.y - 15)];
                require(overlay.frame.origin.x == overlay_origin.x + 20 && overlay.frame.origin.y == overlay_origin.y - 15,
                    "Dragging the window displaced its related panel");
                ui.dispose_window(12);
                require(window.frame.origin.x == origin.x + 20 && window.frame.origin.y == origin.y - 15,
                    "Rebuilding presentation discarded the dragged position");
                drain(ui);
                auto input = [&](NSEventType type, SEL selector, UIEvent::Kind kind, double x, double y) {
                    NSEvent* native = [NSEvent mouseEventWithType:type location:NSMakePoint(x, window.contentView.bounds.size.height - y)
                        modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:window.windowNumber
                        context:nil eventNumber:1 clickCount:1 pressure:1];
                    [NSApp sendAction:selector to:window.contentView from:native];
                    UIEvent event{UIEvent::Kind::update};
                    require(ui.poll(event,0) && event.kind == kind && event.x == 300 && event.y == 300,
                        "Event did not share the logical inverse");
                };
                // The window's logical origin is (100,200): a point 200 right of it and 100 below is (300,300) at 1:1.
                const double s = ui.presentation_scale();
                input(NSEventTypeRightMouseDown,@selector(rightMouseDown:),UIEvent::Kind::mouse_down,200*s,100*s);
                input(NSEventTypeRightMouseUp,@selector(rightMouseUp:),UIEvent::Kind::mouse_up,200*s,100*s);
                input(NSEventTypeLeftMouseDragged,@selector(mouseDragged:),UIEvent::Kind::mouse_moved,200*s,100*s);
                CommandContext context; context.ready = true; context.identity = 123; context.actions[0] = 1000;
                ui.update_commands(context,"Ready");
                auto item = named(NSApp.mainMenu,@"continue_game");
                require(item.enabled, "Ready Continue menu unavailable");
                [NSApp sendAction:item.action to:item.target from:item];
                require(!item.enabled, "Accepted command did not immediately disable duplicates");
                [NSApp sendAction:item.action to:item.target from:item];
                UIEvent event{UIEvent::Kind::update};
                require(ui.poll(event,0) && event.kind == UIEvent::Kind::command && event.message == 0 && event.command_context == 123,
                    "Named menu did not queue the single original command identity");
                require(!ui.poll(event,0), "Duplicate command was queued");
                context.actions[1] = 1022;
                auto expect_save = [&] {
                    require(ui.poll(event,0) && event.kind == UIEvent::Kind::command && event.message == 1 &&
                        event.command_context == 123, "Save menu/shortcut diverged from named command");
                    require(!ui.poll(event,0), "Save produced duplicate input");
                };
                ui.update_commands(context,"Ready");
                auto file_save = named(NSApp.mainMenu,@"save_game");
                [NSApp sendAction:file_save.action to:file_save.target from:file_save];
                expect_save();
                for (NSString* identifier in @[@"continue_game", @"save_game"]) {
                    ui.update_commands(context,"Ready");
                    app.menuTestEvent = [NSEvent mouseEventWithType:NSEventTypeLeftMouseUp location:NSZeroPoint
                        modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:window.windowNumber
                        context:nil eventNumber:1 clickCount:1 pressure:0];
                    auto mouse_item = named(NSApp.mainMenu,identifier);
                    @try { [NSApp sendAction:mouse_item.action to:mouse_item.target from:mouse_item]; }
                    @catch (NSException* exception) {
                        app.menuTestEvent = nil;
                        throw std::runtime_error(std::string("Mouse menu action raised: ") + exception.reason.UTF8String);
                    }
                    app.menuTestEvent = nil;
                    require(ui.poll(event,0) && event.kind == UIEvent::Kind::command && event.command_context == 123 &&
                        event.message == ([identifier isEqualToString:@"save_game"] ? 1u : 0u),
                        "Mouse menu selection did not dispatch the original command");
                    require(!ui.poll(event,0), "Mouse menu selection dispatched twice");
                }
                auto key = [&](NSString* characters, unsigned short code, bool repeat, double age, NSEventModifierFlags modifiers) {
                    NSEvent* native = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:modifiers
                        timestamp:NSProcessInfo.processInfo.systemUptime-age windowNumber:window.windowNumber context:nil
                        characters:characters charactersIgnoringModifiers:characters isARepeat:repeat keyCode:code];
                    [NSApp postEvent:native atStart:NO];
                };
                ui.update_commands(context,"Ready",true);
                key(@"s",1,false,0,NSEventModifierFlagCommand);
                require(ui.poll(event,0) && event.kind == UIEvent::Kind::quick_save,
                    "Command-S did not queue the quick-save request");
                require(!ui.poll(event,0), "Quick save produced duplicate input");
                // Releasing Command before S must still consume S's key-up;
                // a nested original filename editor never received its down.
                NSEvent* released = [NSEvent keyEventWithType:NSEventTypeKeyUp location:NSZeroPoint modifierFlags:0
                    timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:window.windowNumber context:nil
                    characters:@"s" charactersIgnoringModifiers:@"s" isARepeat:NO keyCode:1];
                [NSApp postEvent:released atStart:NO];
                require(!ui.poll(event,0), "Host shortcut release leaked into the original dialog");
                ui.update_commands(context,"Ready");
                key(@"\r",36,true,0,NSEventModifierFlagCommand);
                require(!ui.poll(event,0), "Autorepeat dispatched Continue");
                key(@"\r",36,false,3,NSEventModifierFlagCommand);
                require(!ui.poll(event,0), "Stale busy shortcut dispatched Continue");
                ui.update_commands({},"File dialog");
                key(@"s",1,false,0,NSEventModifierFlagCommand);
                require(!ui.poll(event,0), "Disabled Save reached a text field");
                ui.update_commands({},"File dialog",true);
                key(@"s",1,false,0,NSEventModifierFlagCommand);
                require(ui.poll(event,0) && event.kind == UIEvent::Kind::quick_save,
                    "Quick save was unavailable in a file dialog");
                key(@"s",1,false,0,0);
                require(ui.poll(event,0) && event.kind == UIEvent::Kind::key_down && (event.message & 255) == 's',
                    "Ordinary filename character was intercepted");
                require(ui.window_bounds(11,true) == LegacyRect{200,100,800,900}, "Presentation changed original window bounds");
                require(ui.find_window(900,800).window == 0, "Right/bottom edge became clickable");
                const std::vector<std::uint8_t> bitmap(800 * 600 * 4, 0x7f);
                ui.present_window(11,800,600,800*4,bitmap);
                const auto first = ui.save_window_images(temporary / "source1");
                const auto second = ui.save_window_images(temporary / "source2");
                auto bytes = [](const auto& path) { std::ifstream f(path, std::ios::binary); return std::string(std::istreambuf_iterator<char>(f),{}); };
                require(first.size()==1 && second.size()==1 && bytes(first[0]) == bytes(second[0]), "Saving the window changed the source bitmap bytes");
                drain(ui);
                [window performClose:nil];
                [window performClose:nil];
                require(window.visible && ui.poll(event,0) && event.kind == UIEvent::Kind::quit && !ui.poll(event,0),
                    "Native close bypassed the original quit flow or queued it twice");
                ui.create_window(12,13,0x02220000,{300,300,360,420});
                ui.show_window(12,false);
                overlay = [NSApp windowWithWindowNumber:ui.window_number(12)];
                ui.dispose_window(11);
                require(!overlay.parentWindow && ui.window_bounds(12,true) == LegacyRect{300,300,360,420},
                    "Disposing the primary window retained a child link or discarded the guest overlay");
                ui.dispose_window(12);
                ui.dispose_window(10);
            }
            // An old Presentation.plist (it once stored an interface scale) and a corrupt one are both ignored: the window is
            // the classic canvas 1:1 in points either way.
            for (const auto* stored : {"<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>Version</key><integer>1</integer><key>InterfaceScale</key><string>200</string></dict></plist>",
                                       "<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>Version</key><integer>1</integer><key>InterfaceScale</key><string>fit</string></dict></plist>",
                                       "broken"}) {
                { std::ofstream file(preference); file << stored; }
                NativeUI reopened(preference);
                reopened.create_window(11,13,0x02200000,{200,100,800,900});
                reopened.show_window(11,true);
                drain(reopened);
                NSWindow* again = [NSApp windowWithWindowNumber:reopened.window_number(11)];
                const auto scale = reopened.presentation_scale();
                require(again && scale <= 1 && again.contentView.bounds.size.width == 800 * scale && again.contentView.bounds.size.height == 600 * scale,
                        "A stored interface scale still changed the presentation");
                reopened.dispose_window(11);
            }
            std::filesystem::remove_all(temporary);
            std::cout << "No interface scale menu, 1:1 presentation, stored scales ignored, bitmap invariance and named command queue passed\n";
            return 0;
        } catch (const std::exception& e) {
            std::cerr << e.what() << '\n'; std::filesystem::remove_all(temporary); return 1;
        }
    }
}
