// Phần của TechDictionary/SpellFix chỉ có trên macOS: đọc file trong bundle và file của người dùng.
#import <Foundation/Foundation.h>
#include "MacResources.h"
#include "SpellFix.h"
#include "TechDictionary.h"

static std::string ReadBundleFile(NSString *name) {
    NSString *path = [[NSBundle mainBundle] pathForResource:[name stringByDeletingPathExtension]
                                                     ofType:[name pathExtension]];
    NSData *data = path ? [NSData dataWithContentsOfFile:path] : nil;
    return data ? std::string((const char *)data.bytes, data.length) : std::string();
}

static std::string ReadFileAt(const std::string &path) {
    NSData *data = [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:path.c_str()]];
    return data ? std::string((const char *)data.bytes, data.length) : std::string();
}

namespace ZonkeyMac {

std::string UserDictPath() {
    NSString *dir = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/Zonkey"];
    [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
    return std::string([[dir stringByAppendingPathComponent:@"zonkey-dict.txt"] UTF8String]);
}

bool LoadData() {
    std::string dict = ReadBundleFile(@"zonkey-dict.txt");
    std::string words = ReadBundleFile(@"english-words.txt");
    TechDictionary::LoadFromText(dict);
    SpellFix::LoadFromText(words);

    const std::string user = UserDictPath();
    if (![[NSFileManager defaultManager] fileExistsAtPath:[NSString stringWithUTF8String:user.c_str()]]) {
        NSString *hint =
            @"# Zonkey - từ điển của bạn\n"
            @"# Zonkey đã có sẵn hơn 1.000 từ IT bên trong. File này để bạn thêm hoặc bỏ bớt.\n"
            @"# Thêm từ: mỗi dòng một từ (chỉ chữ a-z), ví dụ:  mycompany\n"
            @"# Bỏ một từ có sẵn (để gõ lại từ tiếng Việt trùng phím): thêm dấu trừ, ví dụ:  -max\n"
            @"# Dòng bắt đầu bằng # là ghi chú. Sửa xong hãy khởi động lại Zonkey.\n";
        [hint writeToFile:[NSString stringWithUTF8String:user.c_str()] atomically:YES encoding:NSUTF8StringEncoding error:nil];
    } else {
        TechDictionary::ApplyUserText(ReadFileAt(user));
    }
    return !dict.empty() && !words.empty();
}

} // namespace ZonkeyMac
