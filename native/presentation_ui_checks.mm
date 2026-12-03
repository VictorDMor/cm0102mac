#include "ui_bridge.hpp"
#import <AppKit/AppKit.h>
#include <cmath>
#include <fstream>
#include <functional>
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

void pump(double seconds) { [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]]; }
bool wait_for(const std::function<bool()>& done, double seconds) {
    const auto until = [NSDate dateWithTimeIntervalSinceNow:seconds];
    while (!done()) {
        if ([until timeIntervalSinceNow] <= 0) return false;
        NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:.02]
                                               inMode:NSDefaultRunLoopMode dequeue:YES];
        if (event) [NSApp sendEvent:event];
    }
    return true;
}
// Where the fit draws logical point (x, y) of the canvas, in view points: the same arithmetic as presentation_fit, done
// here independently from the view size, the canvas and the mode.
NSPoint fitted_point(NSView* view, double canvas_width, double canvas_height, bool enlarge, double x, double y) {
    const auto w = view.bounds.size.width, h = view.bounds.size.height, b = view.window.backingScaleFactor;
    const auto fit = std::min(w / canvas_width, h / canvas_height);
    const auto s = fit >= 1 && !enlarge ? 1. : fit;
    const auto ox = std::round((w - canvas_width * s) / 2 * b) / b, oy = std::round((h - canvas_height * s) / 2 * b) / b;
    return NSMakePoint(ox + x * s, oy + y * s);
}
// A click at a view point (downward Y) must reach the game at the logical point the fit says.
void click(NativeUI& ui, NSWindow* window, NSPoint point, int x, int y, const char* message) {
    NSEvent* native = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDown
        location:NSMakePoint(point.x, window.contentView.bounds.size.height - point.y) modifierFlags:0
        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:window.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
    [window.contentView mouseDown:native];
    UIEvent event{UIEvent::Kind::update};
    bool found = false;
    while (ui.poll(event, 0)) if (event.kind == UIEvent::Kind::mouse_down) { found = event.x == x && event.y == y; break; }
    if (!found) throw std::runtime_error(std::string(message) + ": click reached " + std::to_string(event.x) + "," +
                                        std::to_string(event.y) + ", expected " + std::to_string(x) + "," + std::to_string(y));
}
// The drawn pixel at a view point: the drawing must sit where clicks go.
double brightness(NSView* view, NSPoint point) {
    NSBitmapImageRep* bitmap = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:bitmap];
    const auto sx = bitmap.pixelsWide / view.bounds.size.width, sy = bitmap.pixelsHigh / view.bounds.size.height;
    NSColor* color = [[bitmap colorAtX:NSInteger(point.x * sx) y:NSInteger(point.y * sy)] colorUsingColorSpace:NSColorSpace.genericRGBColorSpace];
    return (color.redComponent + color.greenComponent + color.blueComponent) / 3;
}
// The user owns the window: zoom it, switch between an adaptive canvas and a legacy 800x600 one and back, resize it
// before the game rebuilds, and toggle full screen. The game never changes the frame, and drawing and clicks share one fit.
void window_ownership() {
    NativeUI ui;
    ui.set_menu_bar({});
    const LegacyRect origin{200, 100, 800, 900};   // the canvas's logical top-left is (100, 200)
    ui.create_window(11, 13, 0x02200000, origin);
    ui.show_window(11, true);
    // Full screen needs the frontmost application; a test run from a terminal is not, and the cooperative activate
    // is refused, so ask the old way.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    [NSApp activateIgnoringOtherApps:YES];
#pragma clang diagnostic pop
    [NSApp finishLaunching];
    wait_for([] { return NSApp.active; }, 2);
    drain(ui);
    NSWindow* window = [NSApp windowWithWindowNumber:ui.window_number(11)];
    require(window && (window.styleMask & NSWindowStyleMaskResizable) &&
            (window.collectionBehavior & NSWindowCollectionBehaviorFullScreenPrimary) &&
            NSEqualSizes(window.contentMinSize, NSMakeSize(800, 600)), "Primary window cannot be resized, zoomed or made full screen");
    auto item = named(NSApp.mainMenu, @"toggle_full_screen");
    require(item && item.action == @selector(toggleFullScreen:) && item.target == window && item.enabled &&
            [item.keyEquivalent isEqualToString:@"f"] && [item.title isEqualToString:@"Enter Full Screen"], "View > Enter Full Screen (Control-Command-F) missing");
    NSView* view = window.contentView;
    const std::vector<std::uint8_t> white(800 * 600 * 4, 0xff);
    // The user makes the window smaller, then zooms it.
    [window setFrame:[window frameRectForContentRect:NSMakeRect(40, 40, 1000, 700)] display:NO];
    [window zoom:nil];
    const auto zoomed = window.frame;
    const auto size = view.bounds.size;
    require(size.width >= 1000 && size.height >= 700, "Zoom did not enlarge the window");
    // Adaptive screen: the canvas is the view; once committed, 1:1 and filling the view.
    const auto adaptive = ui.adaptive_canvas(true);
    require(adaptive == view_canvas(size.width, size.height), "Adaptive canvas is not the zoomed view");
    ui.commit_canvas(adaptive);
    require(NSEqualRects(window.frame, zoomed) && ui.presentation_scale() == 1, "Committing the adaptive canvas moved the window");
    click(ui, window, fitted_point(view, adaptive.width, adaptive.height, false, 10.5, 20.5), 110, 220, "Adaptive 1:1");
    // A legacy screen: 800x600, scaled up and letterboxed in the same window.
    require(ui.adaptive_canvas(false) == GuiCanvas{} && NSEqualRects(window.frame, zoomed), "Legacy request moved the window");
    ui.commit_canvas({800, 600});
    require(NSEqualRects(window.frame, zoomed), "A legacy screen returned the window to its original size");
    const auto s = std::min(size.width / 800, size.height / 600);
    require(std::abs(ui.presentation_scale() - s) < 1e-9, "Legacy canvas not scaled to fit the window");
    click(ui, window, fitted_point(view, 800, 600, true, 200.5, 300.5), 300, 500, "Legacy scaled");
    click(ui, window, fitted_point(view, 800, 600, true, 799.5, 599.5), 899, 799, "Legacy scaled corner");
    ui.present_window(11, 800, 600, 800 * 4, white);
    require(brightness(view, fitted_point(view, 800, 600, true, 400, 300)) > .9, "The legacy canvas is not drawn where clicks go");
    const auto bar = fitted_point(view, 800, 600, true, 0, 0);
    if (bar.x >= 2) {
        click(ui, window, NSMakePoint(1, size.height / 2), int(std::floor(100 + (1 - bar.x) / s)), int(std::floor(200 + (size.height / 2 - bar.y) / s)),
              "Letterbox");
        require(brightness(view, NSMakePoint(1, size.height / 2)) < .2, "The letterbox is not dark: the canvas was stretched");
    }
    // Back to an adaptive screen. Before the rebuild lands the old canvas is still the fit (1:1, centred); after, the view.
    require(ui.adaptive_canvas(true) == adaptive && NSEqualRects(window.frame, zoomed), "Returning to an adaptive screen moved the window");
    click(ui, window, fitted_point(view, 800, 600, false, 10.5, 20.5), 110, 220, "Adaptive before its rebuild");
    ui.commit_canvas(adaptive);
    require(NSEqualRects(window.frame, zoomed) && ui.presentation_scale() == 1, "Adaptive rebuild moved the window");
    click(ui, window, fitted_point(view, adaptive.width, adaptive.height, false, 10.5, 20.5), 110, 220, "Adaptive after its rebuild");
    // The user shrinks the window; until the game rebuilds, the larger canvas is reduced to fit and clicks follow it.
    [window setFrame:[window frameRectForContentRect:NSMakeRect(60, 60, 900, 650)] display:NO];
    const auto shrunk = window.frame;
    require(ui.adaptive_canvas(true) == GuiCanvas{900, 650}, "Resize did not publish the new canvas");
    click(ui, window, fitted_point(view, adaptive.width, adaptive.height, false, 500.5, 300.5), 600, 500, "Between a resize and the rebuild");
    ui.present_window(11, 800, 600, 800 * 4, white);   // a frame of the old size arriving late: drawn by the same fit
    require(brightness(view, fitted_point(view, adaptive.width, adaptive.height, false, 400, 300)) > .9, "Late frame not drawn at the fit");
    ui.commit_canvas({900, 650});
    require(NSEqualRects(window.frame, shrunk), "The rebuild resized the window");
    // Full screen with Control-Command-F (AppKit may show the item as Globe-F, the current standard; both must work):
    // the view is the whole screen; an adaptive canvas follows it, a legacy one letterboxes.
    NSEvent* shortcut = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:NSEventModifierFlagControl | NSEventModifierFlagCommand timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:window.windowNumber context:nil characters:@"\x06" charactersIgnoringModifiers:@"f" isARepeat:NO keyCode:3];
    [NSApp postEvent:shortcut atStart:NO];
    const auto entered = [&] { return (window.styleMask & NSWindowStyleMaskFullScreen) && !window.inLiveResize &&
                                      NSEqualSizes(window.frame.size, window.screen.frame.size); };
    if (!wait_for(entered, 6)) {
        std::cout << "Native full screen unavailable here (the application is not frontmost, or the display sleeps): "
                     "full-screen presentation is unexercised\n";
    } else {
        pump(.3);
        const auto screen = window.screen.frame.size;
        require(NSEqualSizes(view.bounds.size, screen) && ui.adaptive_canvas(true) == view_canvas(screen.width, screen.height),
                "Full screen did not give the adaptive canvas the whole screen");
        require([item.title isEqualToString:@"Exit Full Screen"], "Menu still offers Enter Full Screen");
        ui.commit_canvas(view_canvas(screen.width, screen.height));
        click(ui, window, NSMakePoint(10.5, 20.5), 110, 220, "Full screen adaptive");
        ui.adaptive_canvas(false); ui.commit_canvas({800, 600});
        click(ui, window, fitted_point(view, 800, 600, true, 200.5, 300.5), 300, 500, "Full screen legacy");
        [window toggleFullScreen:nil];
        require(wait_for([&] { return !(window.styleMask & NSWindowStyleMaskFullScreen) && NSEqualRects(window.frame, shrunk); }, 6),
                "Leaving full screen did not restore the window");
        pump(.3);
        require([item.title isEqualToString:@"Enter Full Screen"] && ui.adaptive_canvas(false) == GuiCanvas{},
                "Leaving full screen left the menu or canvas behind");
    }
    ui.dispose_window(11);
}
// The key-down event AppKit would route to the menu for Command + `key`.
NSEvent* command_key(NSString* key, unsigned short code, bool repeat) {
    return [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:NSEventModifierFlagCommand
        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:0 context:nil
        characters:key charactersIgnoringModifiers:key isARepeat:repeat keyCode:code];
}
// How many enabled items of the whole menu bar own Command + `key` (a shortcut taken twice would never reach its command).
int key_owners(NSMenu* menu, NSString* key) {
    int owners = 0;
    for (NSMenuItem* entry in menu.itemArray) {
        if (entry.submenu) owners += key_owners(entry.submenu, key);
        else if (!entry.hidden && entry.enabled && [entry.keyEquivalent isEqualToString:key] &&
                 (entry.keyEquivalentModifierMask & NSEventModifierFlagCommand)) ++owners;
    }
    return owners;
}
NSView* toast_in(NSView* view) {
    for (NSView* sub in view.subviews) if ([NSStringFromClass(sub.class) isEqualToString:@"CMToastView"]) return sub;
    return nil;
}
// Command-H (recover and soothe the squad) and Command-E (extend every contract): menu items that exist, carry their
// key and are enabled only where the squad's God Mode drop-down items are, the events they queue, and the
// transient message drawn beside the God Mode button.
void squad_god_mode_menu(CMMenuCheckApplication* app, NativeUI& ui) {
    auto recover = named(NSApp.mainMenu, @"recover_players"), extend = named(NSApp.mainMenu, @"extend_contracts");
    ui.update_commands({}, "Dialog");
    require(recover && extend && recover.hidden && extend.hidden && !recover.enabled && !extend.enabled &&
            ![recover.keyEquivalent length] && ![extend.keyEquivalent length],
        "The God Mode shortcuts are exposed outside a squad");
    require(key_owners(NSApp.mainMenu, @"h") == 0 && key_owners(NSApp.mainMenu, @"e") == 0 &&
            ![NSApp.mainMenu performKeyEquivalent:command_key(@"h", 4, false)] &&
            ![NSApp.mainMenu performKeyEquivalent:command_key(@"e", 14, false)],
        "Command-H or Command-E is taken outside the squad (by the God Mode items or by another menu item)");
    // A squad whose drop-down has only Extend All Contracts: Command-E alone.
    CommandContext context;
    context.ready = true; context.identity = 777;
    context.actions[std::size_t(DirectCommand::best_xi)] = 30004;
    context.best_xi_title = "Melhor 11";
    context.actions[std::size_t(DirectCommand::extend_contracts)] = 30021;
    context.extend_contracts_title = "Renovar Todos os Contratos por 1 Ano";
    ui.update_commands(context, "Ready");
    require(extend.enabled && !extend.hidden && [extend.keyEquivalent isEqualToString:@"e"] &&
            extend.keyEquivalentModifierMask == NSEventModifierFlagCommand &&
            [extend.title isEqualToString:@"Renovar Todos os Contratos por 1 Ano"] &&
            recover.hidden && !recover.enabled && ![recover.keyEquivalent length],
        "Command-E must be offered alone when the squad has only the contract item");
    ui.update_commands({}, "Dialog");
    // The full drop-down.
    context.actions[std::size_t(DirectCommand::recover_players)] = 30005;
    context.recover_players_title = "Recuperar jogadores + Remover Insatisfa\347\365es"; // The game's single-byte encoding.
    ui.update_commands(context, "Ready");
    require(recover.enabled && !recover.hidden && [recover.keyEquivalent isEqualToString:@"h"] &&
            recover.keyEquivalentModifierMask == NSEventModifierFlagCommand &&
            [recover.title isEqualToString:@"Recuperar jogadores + Remover Insatisfações"],
        "Command-H lost its localized title, key or enabled state");
    require(key_owners(NSApp.mainMenu, @"h") == 1 && key_owners(NSApp.mainMenu, @"e") == 1 && key_owners(NSApp.mainMenu, @"a") == 1,
        "Command-A/H/E must each have exactly one enabled menu owner on the squad");
    UIEvent event{UIEvent::Kind::update};
    app.menuTestEvent = command_key(@"h", 4, false);
    require([NSApp.mainMenu performKeyEquivalent:app.menuTestEvent], "Command-H did not activate Recover Players");
    app.menuTestEvent = nil;
    require(ui.poll(event, 0) && event.kind == UIEvent::Kind::command &&
            event.message == std::uint32_t(DirectCommand::recover_players) && event.command_context == context.identity,
        "Command-H lost its queued game command/context");
    require(!recover.enabled && !extend.enabled && !ui.poll(event, 0), "Command-H queued a duplicate or left the others enabled");
    ui.update_commands(context, "Ready");
    app.menuTestEvent = command_key(@"h", 4, true);
    [NSApp.mainMenu performKeyEquivalent:app.menuTestEvent];
    app.menuTestEvent = nil;
    require(!ui.poll(event, 0), "A repeated Command-H ran the recovery again");
    app.menuTestEvent = command_key(@"e", 14, false);
    require([NSApp.mainMenu performKeyEquivalent:app.menuTestEvent], "Command-E did not activate Extend All Contracts");
    app.menuTestEvent = nil;
    require(ui.poll(event, 0) && event.kind == UIEvent::Kind::command &&
            event.message == std::uint32_t(DirectCommand::extend_contracts) && event.command_context == context.identity,
        "Command-E lost its queued game command/context");
    ui.update_commands(context, "Ready");
    app.menuTestEvent = command_key(@"e", 14, true);
    [NSApp.mainMenu performKeyEquivalent:app.menuTestEvent];
    app.menuTestEvent = nil;
    require(!ui.poll(event, 0), "A repeated Command-E extended the contracts again");
    // A stale context (another screen) is refused by the game, and the keys vanish with the squad.
    ui.update_commands({}, "Dialog");
    require(recover.hidden && extend.hidden && !recover.enabled && !extend.enabled &&
            ![NSApp.mainMenu performKeyEquivalent:command_key(@"h", 4, false)] &&
            ![NSApp.mainMenu performKeyEquivalent:command_key(@"e", 14, false)] && !ui.poll(event, 0),
        "The God Mode shortcuts survived leaving the squad");

    // The transient message, beside the God Mode button (canvas coordinates 446..556 x 300..320 of the game window).
    ui.create_window(11, 13, 0x02200000, LegacyRect{200, 100, 800, 900});
    ui.show_window(11, true);
    ui.commit_canvas({800, 600});
    drain(ui);
    NSWindow* window = [NSApp windowWithWindowNumber:ui.window_number(11)];
    require(window != nil, "No game window for the squad message");
    NSView* view = window.contentView;
    const std::string players = "Jogadores recuperados e felizes!", contracts = "Todos os contratos renovados por +1 ano!";
    ui.show_toast(players);
    require(!toast_in(view), "A message appeared before the squad reported where its God Mode button is");
    context.god_mode_rect = std::array<std::int32_t, 4>{446, 300, 556, 320};
    ui.update_commands(context, "Ready");
    ui.show_toast(players);
    NSView* toast = toast_in(view);
    require(toast && [toast.accessibilityValue isEqualToString:@"Jogadores recuperados e felizes!"], "The squad message is not shown");
    const auto button = fitted_point(view, 800, 600, true, 446, 300);
    const auto scale = std::min(view.bounds.size.width / 800, view.bounds.size.height / 600);
    require(std::abs(toast.frame.origin.y - button.y) < 1.5 && std::abs(toast.frame.size.height - 20 * scale) < 1.5 &&
            toast.frame.origin.x >= 3.9 && NSMaxX(toast.frame) <= button.x + 0.5 && NSMaxX(toast.frame) >= button.x - 12 * scale - 0.5,
        "The squad message is not at the left of the God Mode button");
    require([view hitTest:NSMakePoint(NSMidX(toast.frame), NSMidY(toast.frame))] != toast, "The squad message takes the mouse");
    ui.show_toast(contracts);
    require(toast_in(view) && [toast_in(view).accessibilityValue isEqualToString:@"Todos os contratos renovados por +1 ano!"] &&
            [view.subviews indexOfObjectPassingTest:^BOOL(NSView* sub, NSUInteger, BOOL*) {
                return [NSStringFromClass(sub.class) isEqualToString:@"CMToastView"]; }] != NSNotFound,
        "A second message did not replace the first");
    {
        int count = 0;
        for (NSView* sub in view.subviews) count += [NSStringFromClass(sub.class) isEqualToString:@"CMToastView"];
        require(count == 1, "Two squad messages are on screen at once");
    }
    // A queued command empties the context until the next boundary; the message and its anchor stay.
    ui.update_commands({}, "Dialog");
    require(toast_in(view), "The message vanished while the game was busy");
    ui.update_commands(context, "Ready");
    require(toast_in(view), "The message vanished when the squad came back");
    // It lasts a second or two and then goes.
    ui.show_toast(players, 0.05);
    wait_for([&] { UIEvent e{UIEvent::Kind::update}; ui.poll(e, 0); return !toast_in(view); }, 1);
    require(!toast_in(view), "The squad message did not expire");
    ui.show_toast(players);
    require(toast_in(view), "A new message did not show after the previous one expired");
    // Leaving the squad (a screen without the button) removes it.
    CommandContext elsewhere;
    elsewhere.ready = true; elsewhere.identity = 888;
    ui.update_commands(elsewhere, "Ready");
    require(!toast_in(view), "The message stayed after leaving the squad");
    ui.show_toast(players);
    require(!toast_in(view), "A message appeared off the squad");
    ui.dispose_window(11);
}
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
    squad_god_mode_menu(app, ui);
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
            window_ownership();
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
                    // There is no interface scale to choose; the View menu holds full screen alone.
                    require(!named(NSApp.mainMenu,@"set_interface_scale.125") && !named(NSApp.mainMenu,@"set_interface_scale.fit") &&
                        [[NSApp.mainMenu itemWithTitle:@"View"].submenu.itemArray indexesOfObjectsPassingTest:
                            ^BOOL(NSMenuItem* entry, NSUInteger, BOOL*) { return !entry.hidden; }].count == 1 &&
                        named(NSApp.mainMenu,@"toggle_full_screen"),
                        "An interface scale menu is still offered, or full screen is not");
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
                // The window fills the usable screen by default; the classic canvas is scaled to fit it.
                require(NSEqualRects(window.frame, NSScreen.mainScreen.visibleFrame) &&
                    window.frame.size.height > window.contentView.bounds.size.height && !desktop.visible,
                    "The window does not fill the usable screen by default");
                const auto content_size = window.contentView.bounds.size;
                require(std::abs(ui.presentation_scale() - std::min(content_size.width / 800, content_size.height / 600)) < 1e-9,
                    "The classic canvas is not scaled to fit the window");
                // The user makes it smaller, then drags it.
                [window setFrame:[window frameRectForContentRect:NSMakeRect(NSMinX(window.frame) + 10, NSMinY(window.frame) + 10, 900, 680)] display:NO];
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
                // The window's logical origin is (100,200): (300,300) is 200.5 right of it and 100.5 below, through the fit.
                const auto at = fitted_point(window.contentView, 800, 600, true, 200.5, 100.5);
                input(NSEventTypeRightMouseDown,@selector(rightMouseDown:),UIEvent::Kind::mouse_down,at.x,at.y);
                input(NSEventTypeRightMouseUp,@selector(rightMouseUp:),UIEvent::Kind::mouse_up,at.x,at.y);
                input(NSEventTypeLeftMouseDragged,@selector(mouseDragged:),UIEvent::Kind::mouse_moved,at.x,at.y);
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
            // An old Presentation.plist (it once stored an interface scale), a corrupt one and an off-screen frame are all
            // ignored: the window fills the usable screen.
            for (const auto* stored : {"<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>Version</key><integer>2</integer><key>Frame</key><string>{{-30000, 5000}, {1000, 700}}</string></dict></plist>",
                                       "<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>Version</key><integer>2</integer><key>Frame</key><string>{{0, 0}, {300, 200}}</string></dict></plist>",
                                       "<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>Version</key><integer>1</integer><key>InterfaceScale</key><string>200</string></dict></plist>",
                                       "<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>Version</key><integer>1</integer><key>InterfaceScale</key><string>fit</string></dict></plist>",
                                       "broken"}) {
                { std::ofstream file(preference); file << stored; }
                NativeUI reopened(preference);
                reopened.create_window(11,13,0x02200000,{200,100,800,900});
                reopened.show_window(11,true);
                drain(reopened);
                NSWindow* again = [NSApp windowWithWindowNumber:reopened.window_number(11)];
                require(again && NSEqualRects(again.frame, NSScreen.mainScreen.visibleFrame),
                        "A stored interface scale, corrupt file or unusable frame changed the window");
                reopened.dispose_window(11);
            }
            // A frame the user chose is remembered between launches.
            NSRect chosen = NSZeroRect;
            {
                NativeUI first(preference);
                first.create_window(11,13,0x02200000,{200,100,800,900});
                first.show_window(11,true);
                NSWindow* window = [NSApp windowWithWindowNumber:first.window_number(11)];
                const auto area = NSScreen.mainScreen.visibleFrame;
                chosen = [window frameRectForContentRect:NSMakeRect(NSMinX(area) + 30, NSMinY(area) + 20, 960, 640)];
                [window setFrame:chosen display:NO];
                first.dispose_window(11);
            }
            {
                NativeUI second(preference);
                second.create_window(11,13,0x02200000,{200,100,800,900});
                second.show_window(11,true);
                NSWindow* window = [NSApp windowWithWindowNumber:second.window_number(11)];
                require(NSEqualRects(window.frame, chosen), "The window frame was not remembered between launches");
                second.dispose_window(11);
            }
            std::filesystem::remove_all(temporary);
            std::cout << "Window ownership (zoom, legacy/adaptive canvases, resize before rebuild, full screen), one fit for drawing and clicks, "
                         "remembered frame, stored scales ignored, bitmap invariance and named command queue passed\n";
            return 0;
        } catch (const std::exception& e) {
            std::cerr << e.what() << '\n'; std::filesystem::remove_all(temporary); return 1;
        }
    }
}
