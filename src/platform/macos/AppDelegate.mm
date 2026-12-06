#import "AppDelegate.h"
#import "MacHookManager.h"
#import "MacInputInjector.h"
#import "CayEngine.h"
#import "MacResources.h"
#import "SpellFix.h"
#import "TechDictionary.h"
#import "build_info.h"
#import <ServiceManagement/ServiceManagement.h>

namespace CayIME {
    Cay::TelexEngine g_engine;
    extern bool g_enabled;
}

@implementation AppDelegate {
    NSStatusItem *statusItem;
}

- (void)applicationDidFinishLaunching:(NSNotification *)aNotification {
    // Single Instance Check
    NSArray *apps = [NSRunningApplication runningApplicationsWithBundleIdentifier:[[NSBundle mainBundle] bundleIdentifier]];
    if ([apps count] > 1) {
        NSAlert *alert = [[NSAlert alloc] init];
        [alert setMessageText:@"Zonkey đang chạy!"];
        [alert runModal];
        [NSApp terminate:nil];
        return;
    }

    // Gắn callback: chèn chữ, từ điển gõ kỹ thuật, từ tiếng Anh, tự sửa lỗi gõ
    CayIME::g_engine.OnInjectText = CayIME::MacInputInjector::ReplaceText;
    if (!ZonkeyMac::LoadData()) {
        NSAlert *alert = [[NSAlert alloc] init];
        [alert setMessageText:@"Thiếu danh sách từ trong Zonkey.app (Contents/Resources)."];
        [alert runModal];
    }
    CayIME::g_engine.OnDictLookup = TechDictionary::Contains;
    CayIME::g_engine.OnContextLookup = TechDictionary::ContainsPair;
    CayIME::g_engine.OnMeaninglessLookup = TechDictionary::IsMeaningless;
    CayIME::g_engine.OnEnglishWord = SpellFix::IsWordLookup;
    [self applyOptions];

    // Chạy Hook
    if (!CayIME::MacHookManager::Initialize()) {
        NSAlert *alert = [[NSAlert alloc] init];
        [alert setMessageText:@"Không thể khởi tạo Hook. Vui lòng cấp quyền Accessibility trong System Preferences."];
        [alert runModal];
        [NSApp terminate:nil];
        return;
    }

    [self setupMenu];
    
    // Lần chạy đầu tiên
    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    if (![defaults boolForKey:@"ZonkeyHasLaunchedBefore"]) {
        NSAlert *alert = [[NSAlert alloc] init];
        [alert setMessageText:@"Zonkey - Lần chạy đầu tiên"];
        [alert setInformativeText:@"Bạn có muốn Zonkey tự động chạy khi khởi động máy không?"];
        [alert addButtonWithTitle:@"Có"];
        [alert addButtonWithTitle:@"Không"];
        
        [NSApp activateIgnoringOtherApps:YES];
        
        if ([alert runModal] == NSAlertFirstButtonReturn) {
            if (statusItem.menu) {
                for (NSMenuItem *item in statusItem.menu.itemArray) {
                    if (item.action == @selector(toggleAutoStart:)) {
                        if (item.state == NSControlStateValueOff) {
                            [self toggleAutoStart:item];
                        }
                        break;
                    }
                }
            }
        }
        
        [defaults setBool:YES forKey:@"ZonkeyHasLaunchedBefore"];
    }

    // Lắng nghe Notification từ HookManager để cập nhật giao diện khi toggle bằng phím tắt
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(handleToggleNotification:) name:@"ToggleIMENotification" object:nil];
}

- (void)applicationWillTerminate:(NSNotification *)aNotification {
    CayIME::MacHookManager::Shutdown();
}

- (void)setupMenu {
    statusItem = [[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength];
    [self updateIcon];

    NSMenu *menu = [[NSMenu alloc] init];
    menu.delegate = self;

    NSMenuItem *toggleItem = [[NSMenuItem alloc] initWithTitle:@"Bật / Tắt (Cmd + Shift)" action:@selector(toggleFromMenu) keyEquivalent:@""];
    [menu addItem:toggleItem];
    
    [menu addItem:[NSMenuItem separatorItem]];

    // Hai tuỳ chọn như bản Windows (lưu trong NSUserDefaults)
    NSMenuItem *spellItem = [[NSMenuItem alloc] initWithTitle:@"Tự sửa lỗi gõ tiếng Anh" action:@selector(toggleOption:) keyEquivalent:@""];
    spellItem.representedObject = @"ZonkeySpellFix";
    spellItem.state = [self optionOn:@"ZonkeySpellFix" defaultValue:YES] ? NSControlStateValueOn : NSControlStateValueOff;
    [menu addItem:spellItem];

    NSMenuItem *initialsItem = [[NSMenuItem alloc] initWithTitle:@"Cho phép f, j, w, z làm phụ âm đầu" action:@selector(toggleOption:) keyEquivalent:@""];
    initialsItem.representedObject = @"ZonkeyExtraInitials";
    initialsItem.state = [self optionOn:@"ZonkeyExtraInitials" defaultValue:NO] ? NSControlStateValueOn : NSControlStateValueOff;
    [menu addItem:initialsItem];

    NSMenuItem *dictItem = [[NSMenuItem alloc] initWithTitle:@"Mở từ điển của bạn" action:@selector(openUserDict) keyEquivalent:@""];
    [menu addItem:dictItem];

    [menu addItem:[NSMenuItem separatorItem]];

    NSMenuItem *autoStartItem = [[NSMenuItem alloc] initWithTitle:@"Khởi động cùng macOS" action:@selector(toggleAutoStart:) keyEquivalent:@""];
    NSString *bundleID = [[NSBundle mainBundle] bundleIdentifier];
    NSString *plistPath = [NSString stringWithFormat:@"%@/Library/LaunchAgents/%@.plist", NSHomeDirectory(), bundleID];
    if ([[NSFileManager defaultManager] fileExistsAtPath:plistPath]) {
        [autoStartItem setState:NSControlStateValueOn];
    } else {
        [autoStartItem setState:NSControlStateValueOff];
    }
    [menu addItem:autoStartItem];

    NSMenuItem *aboutItem = [[NSMenuItem alloc] initWithTitle:@"Giới thiệu" action:@selector(showAbout) keyEquivalent:@""];
    [menu addItem:aboutItem];

    NSMenuItem *quitItem = [[NSMenuItem alloc] initWithTitle:@"Thoát" action:@selector(quitApp) keyEquivalent:@"q"];
    [menu addItem:quitItem];

    statusItem.menu = menu;
}

// Icon thanh menu giống bản Windows: một chữ cái trên ô nền tối bo góc
// (nền tối để chữ trắng vẫn đọc được khi thanh menu sáng).
// V xanh lá = đang gõ tiếng Việt, E trắng = tiếng Anh. Chữ to hơn chữ thanh menu ~15%.
- (NSImage *)menuBarIconWithLetter:(NSString *)letter color:(NSColor *)color {
    NSImage *image = [NSImage imageWithSize:NSMakeSize(18, 18) flipped:NO drawingHandler:^BOOL(NSRect rect) {
        [[NSColor colorWithCalibratedWhite:0.125 alpha:1.0] setFill];
        [[NSBezierPath bezierPathWithRoundedRect:rect xRadius:4 yRadius:4] fill];

        NSFont *font = [NSFont boldSystemFontOfSize:16];
        NSAttributedString *s = [[NSAttributedString alloc] initWithString:letter attributes:@{
            NSFontAttributeName: font,
            NSForegroundColorAttributeName: color
        }];
        // drawAtPoint đặt đường chân chữ ở y - descender; căn giữa theo chiều cao chữ hoa.
        CGFloat x = (rect.size.width - s.size.width) / 2;
        CGFloat y = (rect.size.height - font.capHeight) / 2 + font.descender;
        [s drawAtPoint:NSMakePoint(x, y)];
        return YES;
    }];
    // Giữ màu, không để macOS tô lại thành đen/trắng. Không viết `image.template`:
    // trong file .mm (Objective-C++), `template` là từ khoá của C++.
    [image setTemplate:NO];
    return image;
}

- (void)updateIcon {
    NSImage *icon = CayIME::g_enabled
        ? [self menuBarIconWithLetter:@"V" color:[NSColor colorWithCalibratedRed:0.0 green:0.86 blue:0.35 alpha:1.0]]
        : [self menuBarIconWithLetter:@"E" color:[NSColor whiteColor]];
    if (statusItem.button) {
        statusItem.button.title = @"";
        statusItem.button.image = icon;
    } else {
        statusItem.title = @"";
        statusItem.image = icon;
    }
}

- (BOOL)optionOn:(NSString *)key defaultValue:(BOOL)def {
    id v = [[NSUserDefaults standardUserDefaults] objectForKey:key];
    return v ? [v boolValue] : def;
}

- (void)applyOptions {
    CayIME::g_engine.OnSpellFix = [self optionOn:@"ZonkeySpellFix" defaultValue:YES] ? SpellFix::Lookup : nullptr;
    CayIME::g_engine.allowExtraInitials = [self optionOn:@"ZonkeyExtraInitials" defaultValue:NO];
}

- (void)toggleOption:(NSMenuItem *)item {
    NSString *key = item.representedObject;
    BOOL on = ![self optionOn:key defaultValue:[key isEqualToString:@"ZonkeySpellFix"]];
    [[NSUserDefaults standardUserDefaults] setBool:on forKey:key];
    item.state = on ? NSControlStateValueOn : NSControlStateValueOff;
    [self applyOptions];
    CayIME::MacHookManager::ResetEngine();
}

- (void)openUserDict {
    NSString *path = [NSString stringWithUTF8String:ZonkeyMac::UserDictPath().c_str()];
    [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:path]];
}

- (void)toggleFromMenu {
    [self toggleIME];
}

- (void)handleToggleNotification:(NSNotification*)notif {
    [self toggleIME];
}

- (void)toggleIME {
    CayIME::g_enabled = !CayIME::g_enabled;
    CayIME::MacHookManager::ResetEngine();
    [self updateIcon];
}

- (void)toggleAutoStart:(NSMenuItem *)item {
    NSString *bundleID = [[NSBundle mainBundle] bundleIdentifier];
    NSString *execPath = [[NSBundle mainBundle] executablePath];
    NSString *launchAgentsDir = [NSString stringWithFormat:@"%@/Library/LaunchAgents", NSHomeDirectory()];
    NSString *plistPath = [NSString stringWithFormat:@"%@/%@.plist", launchAgentsDir, bundleID];
    
    NSFileManager *fm = [NSFileManager defaultManager];
    
    if ([fm fileExistsAtPath:plistPath]) {
        [fm removeItemAtPath:plistPath error:nil];
        [item setState:NSControlStateValueOff];
    } else {
        if (![fm fileExistsAtPath:launchAgentsDir]) {
            [fm createDirectoryAtPath:launchAgentsDir withIntermediateDirectories:YES attributes:nil error:nil];
        }
        
        NSDictionary *plistDict = @{
            @"Label": bundleID,
            @"ProgramArguments": @[execPath],
            @"RunAtLoad": @YES
        };
        
        [plistDict writeToFile:plistPath atomically:YES];
        [item setState:NSControlStateValueOn];
    }
}

- (void)showAbout {
    NSAlert *alert = [[NSAlert alloc] init];
    NSString *ver = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
    [alert setMessageText:[NSString stringWithFormat:@"Zonkey v%@ (%s) – Gõ Telex Việt + Anh cho dân IT", ver, ZONKEY_COMMIT]];
    [alert setInformativeText:@"aa→â  aw→ă  dd→đ  ee→ê  oo→ô  ow→ơ  uw→ư\n"
                              @"s=sắc  f=huyền  r=hỏi  x=ngã  j=nặng\n\n"
                              @"Từ điển của bạn: menu → Mở từ điển của bạn\n"
                              @"License: GPL-3.0 (dựa trên Cay – github.com/tctvn/cay)"];
    [alert runModal];
}

- (void)quitApp {
    [NSApp terminate:nil];
}

@end

AppDelegate *g_delegate = nil;

int main(int argc, const char * argv[]) {
    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        g_delegate = [[AppDelegate alloc] init];
        app.delegate = g_delegate;
        [app run];
    }
    return 0;
}
